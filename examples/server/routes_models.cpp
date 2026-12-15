#include "routes.h"

#include <chrono>
#include <optional>

#include "async_jobs.h"
#include "metrics.h"
#include "model_catalog.h"

class SynchronousContextJob {
    AsyncJobManager& manager_;
    const SDSvrParams& params_;

public:
    explicit SynchronousContextJob(const ServerRuntime& runtime)
        : manager_(*runtime.async_job_manager), params_(*runtime.svr_params) {
        std::lock_guard<std::mutex> lock(manager_.mutex);
        ++manager_.synchronous_jobs;
    }

    SynchronousContextJob(const SynchronousContextJob&)            = delete;
    SynchronousContextJob& operator=(const SynchronousContextJob&) = delete;

    ~SynchronousContextJob() {
        {
            std::lock_guard<std::mutex> lock(manager_.mutex);
            --manager_.synchronous_jobs;
            manager_.record_context_job_completion(params_);
        }
        manager_.cv.notify_one();
    }
};

class QueuedRequest {
    AsyncJobManager& manager_;
    bool queued_ = false;

public:
    explicit QueuedRequest(const ServerRuntime& runtime)
        : manager_(*runtime.async_job_manager) {}

    QueuedRequest(const QueuedRequest&)            = delete;
    QueuedRequest& operator=(const QueuedRequest&) = delete;

    bool enter(int limit) {
        std::lock_guard<std::mutex> lock(manager_.mutex);
        if (limit >= 0 && manager_.queued_requests >= static_cast<size_t>(limit))
            return false;
        ++manager_.queued_requests;
        queued_ = true;
        return true;
    }

    void leave() {
        if (!queued_)
            return;
        std::lock_guard<std::mutex> lock(manager_.mutex);
        --manager_.queued_requests;
        queued_ = false;
    }

    ~QueuedRequest() { leave(); }
};

static void model_error(httplib::Response& res, int status, const std::string& code, const std::string& message) {
    res.status = status;
    res.set_content(json({{"error", message}, {"code", code}}).dump(), "application/json");
}

httplib::Server::Handler RuntimeRoutes::protect(httplib::Server::Handler handler) {
    ServerRuntime* runtime = &runtime_;
    return [runtime, handler](const httplib::Request& req, httplib::Response& res) {
        const bool generation = req.path == "/sdapi/v1/txt2img" || req.path == "/sdapi/v1/img2img" ||
                                req.path == "/v1/images/generations" || req.path == "/v1/images/edits";
        if (generation) {
            std::optional<SynchronousContextJob> job;
            std::unique_lock<std::mutex> lock(*runtime->sd_ctx_mutex, std::try_to_lock);
            QueuedRequest queued(*runtime);
            if (!lock.owns_lock() && !queued.enter(runtime->svr_params->max_queued_requests)) {
                res.set_header("Retry-After", "1");
                model_error(res, 429, "queue_full", "Too many requests are waiting for the model");
                return;
            }
            job.emplace(*runtime);
            if (!lock.owns_lock())
                lock.lock();
            queued.leave();
            if (!has_current_model(*runtime)) {
                model_error(res, 503, "model_not_loaded", "No current model is configured");
                return;
            }
            RunningGeneration running;
            const auto start = std::chrono::steady_clock::now();
            handler(req, res);
            if (res.status == 200)
                server_metrics().observe_generation(
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        } else {
            handler(req, res);
        }
    };
}

void RuntimeRoutes::get(const std::string& pattern, httplib::Server::Handler handler) {
    if (pattern.find("/sdcpp/v1/jobs/") != std::string::npos) {
        server_.Get(pattern, handler);
        return;
    }
    ServerModels* models = runtime_.models;
    server_.Get(pattern, [models, handler](const httplib::Request& req, httplib::Response& res) {
        std::shared_lock<std::shared_mutex> lock(models->model_mutex);
        handler(req, res);
    });
}

void RuntimeRoutes::post(const std::string& pattern, httplib::Server::Handler handler) {
    server_.Post(pattern, protect(handler));
}

void register_model_endpoints(httplib::Server& svr, ServerRuntime& runtime) {
    svr.Get("/sdcpp/v1/recipes", [&runtime](const httplib::Request&, httplib::Response& res) {
        auto& models = *runtime.models;
        std::lock_guard<std::mutex> lock(models.catalog_mutex);
        json items = json::array();
        for (const auto& entry : models.recipes)
            items.push_back(entry.second);
        res.set_content(json({{"recipes", items}, {"errors", models.catalog_errors}}).dump(), "application/json");
    });
    svr.Get("/sdcpp/v1/model-files", [&runtime](const httplib::Request&, httplib::Response& res) {
        auto& models = *runtime.models;
        std::lock_guard<std::mutex> lock(models.catalog_mutex);
        json items = json::array();
        for (const auto& entry : models.files) {
            const auto& root = entry.second.root;
            const auto path  = root.script_path.empty() || root.script_path == "." ? entry.second.relative_path
                                                                                   : root.script_path + "/" + entry.second.relative_path;
            items.push_back({{"id", entry.first}, {"name", entry.second.name}, {"category", entry.second.category}, {"root", root.id}, {"relative_path", entry.second.relative_path}, {"path", path}});
        }
        res.set_content(json({{"files", items}, {"errors", models.catalog_errors}}).dump(), "application/json");
    });
    svr.Post("/sdcpp/v1/models/refresh", [&runtime](const httplib::Request&, httplib::Response& res) {
        refresh_model_catalog(runtime);
        std::lock_guard<std::mutex> lock(runtime.models->catalog_mutex);
        res.set_content(json({{"errors", runtime.models->catalog_errors}}).dump(), "application/json");
    });
    svr.Get("/sdcpp/v1/models/status", [&runtime](const httplib::Request&, httplib::Response& res) {
        std::shared_lock<std::shared_mutex> lock(runtime.models->model_mutex);
        res.set_content(model_status(runtime).dump(), "application/json");
    });
}

void register_health_endpoint(httplib::Server& svr, ServerRuntime& runtime) {
    // Served without an API key for orchestrator probes, so it reports only the state.
    svr.Get("/health", [&runtime](const httplib::Request&, httplib::Response& res) {
        const auto state = runtime.models->state.load();
        const char* name = state == ServerModelState::Ready     ? "ok"
                           : state == ServerModelState::Loading ? "loading"
                           : state == ServerModelState::Failed  ? "error"
                                                                : "no_model";
        res.status       = state == ServerModelState::Ready ? 200 : 503;
        res.set_header("Cache-Control", "no-store");
        res.set_content(json({{"status", name}}).dump(), "application/json");
    });
}

void register_metrics_endpoint(httplib::Server& svr, ServerRuntime& runtime) {
    // Served without an API key for Prometheus scrapes, so it reports only counts and states.
    svr.Get("/metrics", [&runtime](const httplib::Request&, httplib::Response& res) {
        size_t queued = 0;
        {
            auto& manager = *runtime.async_job_manager;
            std::lock_guard<std::mutex> lock(manager.mutex);
            queued = manager.queued_requests;
        }
        const bool loaded = runtime.models->state.load() == ServerModelState::Ready;
        res.set_header("Cache-Control", "no-store");
        res.set_content(server_metrics().render(queued, loaded), "text/plain; version=0.0.4; charset=utf-8");
    });
}
