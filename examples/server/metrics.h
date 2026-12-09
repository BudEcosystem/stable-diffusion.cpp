#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Prometheus counters and gauges for GET /metrics. Every update is a relaxed
// atomic, so request threads never block on a lock to record a sample.
class ServerMetrics {
public:
    // The synchronous generation routes; sdcpp_requests_total is labelled with one of these.
    static constexpr std::array<std::string_view, 4> routes = {
        "/v1/images/generations",
        "/v1/images/edits",
        "/sdapi/v1/txt2img",
        "/sdapi/v1/img2img",
    };
    static constexpr std::array<double, 10> generation_buckets = {0.5, 1, 2, 5, 10, 20, 30, 60, 120, 300};

    static bool is_generation_route(std::string_view path);

    void record_request(std::string_view path, int status);
    void add_images(uint64_t count);
    void observe_generation(double seconds);
    void generation_started();
    void generation_finished();

    // queued: F6's count of synchronous requests waiting for the generation lock.
    std::string render(size_t queued, bool model_loaded) const;

private:
    static constexpr int max_status = 600;

    std::array<std::array<std::atomic<uint64_t>, max_status>, routes.size()> requests_{};
    std::atomic<uint64_t> images_{0};
    std::array<std::atomic<uint64_t>, generation_buckets.size() + 1> buckets_{};  // last is +Inf
    std::atomic<uint64_t> generation_microseconds_{0};
    std::atomic<int64_t> running_{0};
};

ServerMetrics& server_metrics();

// Marks a generation as running (sdcpp_jobs_running) for the guard's lifetime.
class RunningGeneration {
    ServerMetrics& metrics_;

public:
    explicit RunningGeneration(ServerMetrics& metrics = server_metrics())
        : metrics_(metrics) { metrics_.generation_started(); }

    RunningGeneration(const RunningGeneration&)            = delete;
    RunningGeneration& operator=(const RunningGeneration&) = delete;

    ~RunningGeneration() { metrics_.generation_finished(); }
};
