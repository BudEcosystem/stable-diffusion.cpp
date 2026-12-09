#include "metrics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

static int route_index(std::string_view path) {
    for (size_t i = 0; i < ServerMetrics::routes.size(); ++i) {
        if (ServerMetrics::routes[i] == path)
            return static_cast<int>(i);
    }
    return -1;
}

// Shortest decimal form without exponent: 1004.7, 240000, 0.5.
static std::string format_number(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.6f", value);
    std::string text(buffer);
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.')
        text.pop_back();
    return text;
}

bool ServerMetrics::is_generation_route(std::string_view path) {
    return route_index(path) >= 0;
}

void ServerMetrics::record_request(std::string_view path, int status) {
    const int route = route_index(path);
    if (route < 0 || status < 100 || status >= max_status)
        return;
    requests_[route][status].fetch_add(1, std::memory_order_relaxed);
}

void ServerMetrics::add_images(uint64_t count) {
    images_.fetch_add(count, std::memory_order_relaxed);
}

void ServerMetrics::observe_generation(double seconds) {
    if (!(seconds >= 0))
        seconds = 0;
    seconds = std::min(seconds, 1e9);
    const auto bucket = std::lower_bound(generation_buckets.begin(), generation_buckets.end(), seconds) -
                        generation_buckets.begin();
    buckets_[bucket].fetch_add(1, std::memory_order_relaxed);
    generation_microseconds_.fetch_add(static_cast<uint64_t>(std::llround(seconds * 1e6)), std::memory_order_relaxed);
}

void ServerMetrics::generation_started() {
    running_.fetch_add(1, std::memory_order_relaxed);
}

void ServerMetrics::generation_finished() {
    running_.fetch_sub(1, std::memory_order_relaxed);
}

std::string ServerMetrics::render(size_t queued, bool model_loaded) const {
    std::string out;
    out.reserve(4096);
    const auto line = [&out](const std::string& text) {
        out += text;
        out += '\n';
    };

    line("# HELP sdcpp_jobs_queued Synchronous generation requests waiting for the model.");
    line("# TYPE sdcpp_jobs_queued gauge");
    line("sdcpp_jobs_queued " + std::to_string(queued));

    line("# HELP sdcpp_jobs_running Generations holding the model.");
    line("# TYPE sdcpp_jobs_running gauge");
    line("sdcpp_jobs_running " + std::to_string(std::max<int64_t>(0, running_.load(std::memory_order_relaxed))));

    line("# HELP sdcpp_requests_total Synchronous generation requests by route and HTTP status.");
    line("# TYPE sdcpp_requests_total counter");
    for (size_t route = 0; route < routes.size(); ++route) {
        for (int status = 100; status < max_status; ++status) {
            const auto count = requests_[route][status].load(std::memory_order_relaxed);
            if (count == 0)
                continue;
            line("sdcpp_requests_total{route=\"" + std::string(routes[route]) + "\",code=\"" +
                 std::to_string(status) + "\"} " + std::to_string(count));
        }
    }

    line("# HELP sdcpp_images_total Images generated.");
    line("# TYPE sdcpp_images_total counter");
    line("sdcpp_images_total " + std::to_string(images_.load(std::memory_order_relaxed)));

    line("# HELP sdcpp_generation_seconds Time a synchronous request held the model, successful requests only.");
    line("# TYPE sdcpp_generation_seconds histogram");
    // _count is the sum of the buckets read here, so the series is self-consistent mid-update.
    uint64_t cumulative = 0;
    for (size_t i = 0; i < buckets_.size(); ++i) {
        cumulative += buckets_[i].load(std::memory_order_relaxed);
        const auto le = i < generation_buckets.size() ? format_number(generation_buckets[i]) : std::string("+Inf");
        line("sdcpp_generation_seconds_bucket{le=\"" + le + "\"} " + std::to_string(cumulative));
    }
    line("sdcpp_generation_seconds_sum " +
         format_number(static_cast<double>(generation_microseconds_.load(std::memory_order_relaxed)) / 1e6));
    line("sdcpp_generation_seconds_count " + std::to_string(cumulative));

    line("# HELP sdcpp_model_loaded Whether the configured model is loaded and ready (1) or not (0).");
    line("# TYPE sdcpp_model_loaded gauge");
    line(std::string("sdcpp_model_loaded ") + (model_loaded ? "1" : "0"));
    return out;
}

ServerMetrics& server_metrics() {
    static ServerMetrics metrics;
    return metrics;
}
