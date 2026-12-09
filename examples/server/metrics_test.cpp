// Unit tests for the sd-server Prometheus metrics (examples/server/metrics.cpp).
// Build with -DSD_SERVER_BUILD_TESTS=ON, then `ctest --test-dir <build>/examples/server`;
// or directly from examples/server: c++ -std=c++17 -pthread -I. metrics_test.cpp metrics.cpp

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "metrics.h"

static int failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                   \
        }                                                                 \
    } while (0)

static bool has_line(const std::string& text, const std::string& line) {
    const auto pos = text.find(line + "\n");
    return pos != std::string::npos && (pos == 0 || text[pos - 1] == '\n');
}

#define CHECK_LINE(text, line)                                                     \
    do {                                                                           \
        if (!has_line(text, line)) {                                               \
            std::fprintf(stderr, "%s:%d: missing line: %s\n", __FILE__, __LINE__, \
                         std::string(line).c_str());                               \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

static void test_empty_render() {
    ServerMetrics metrics;
    const auto text = metrics.render(0, false);
    CHECK_LINE(text, "# TYPE sdcpp_jobs_queued gauge");
    CHECK_LINE(text, "sdcpp_jobs_queued 0");
    CHECK_LINE(text, "# TYPE sdcpp_jobs_running gauge");
    CHECK_LINE(text, "sdcpp_jobs_running 0");
    CHECK_LINE(text, "# TYPE sdcpp_requests_total counter");
    CHECK_LINE(text, "# TYPE sdcpp_images_total counter");
    CHECK_LINE(text, "sdcpp_images_total 0");
    CHECK_LINE(text, "# TYPE sdcpp_generation_seconds histogram");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"0.5\"} 0");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"300\"} 0");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"+Inf\"} 0");
    CHECK_LINE(text, "sdcpp_generation_seconds_sum 0");
    CHECK_LINE(text, "sdcpp_generation_seconds_count 0");
    CHECK_LINE(text, "# TYPE sdcpp_model_loaded gauge");
    CHECK_LINE(text, "sdcpp_model_loaded 0");
    CHECK(text.find("sdcpp_requests_total{") == std::string::npos);
    CHECK(!text.empty() && text.back() == '\n');
}

static void test_gauges() {
    ServerMetrics metrics;
    {
        RunningGeneration running(metrics);
        const auto text = metrics.render(2, true);
        CHECK_LINE(text, "sdcpp_jobs_queued 2");
        CHECK_LINE(text, "sdcpp_jobs_running 1");
        CHECK_LINE(text, "sdcpp_model_loaded 1");
    }
    CHECK_LINE(metrics.render(0, true), "sdcpp_jobs_running 0");
}

static void test_requests_by_route_and_code() {
    ServerMetrics metrics;
    metrics.record_request("/sdapi/v1/txt2img", 200);
    metrics.record_request("/sdapi/v1/txt2img", 200);
    metrics.record_request("/sdapi/v1/txt2img", 429);
    metrics.record_request("/v1/images/generations", 401);
    metrics.record_request("/sdapi/v1/options", 200);  // not a generation route
    metrics.record_request("/health", 200);
    metrics.record_request("/sdapi/v1/img2img", 42);  // not an HTTP status
    const auto text = metrics.render(0, false);
    CHECK_LINE(text, "sdcpp_requests_total{route=\"/sdapi/v1/txt2img\",code=\"200\"} 2");
    CHECK_LINE(text, "sdcpp_requests_total{route=\"/sdapi/v1/txt2img\",code=\"429\"} 1");
    CHECK_LINE(text, "sdcpp_requests_total{route=\"/v1/images/generations\",code=\"401\"} 1");
    CHECK(text.find("/sdapi/v1/options") == std::string::npos);
    CHECK(text.find("/health") == std::string::npos);
    CHECK(text.find("code=\"42\"") == std::string::npos);
}

static void test_histogram_is_cumulative_and_inclusive() {
    ServerMetrics metrics;
    metrics.observe_generation(0.7);
    metrics.observe_generation(1.0);  // le is inclusive
    metrics.observe_generation(3.0);
    metrics.observe_generation(1000.0);
    metrics.add_images(4);
    const auto text = metrics.render(0, false);
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"0.5\"} 0");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"1\"} 2");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"2\"} 2");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"5\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"10\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"20\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"30\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"60\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"120\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"300\"} 3");
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"+Inf\"} 4");
    CHECK_LINE(text, "sdcpp_generation_seconds_count 4");
    CHECK_LINE(text, "sdcpp_generation_seconds_sum 1004.7");
    CHECK_LINE(text, "sdcpp_images_total 4");
}

static void test_concurrent_updates_are_exact() {
    ServerMetrics metrics;
    constexpr int threads    = 8;
    constexpr int iterations = 20000;
    std::vector<std::thread> workers;
    for (int t = 0; t < threads; ++t) {
        workers.emplace_back([&metrics] {
            for (int i = 0; i < iterations; ++i) {
                RunningGeneration running(metrics);
                metrics.record_request("/sdapi/v1/txt2img", i % 2 ? 200 : 429);
                metrics.add_images(1);
                metrics.observe_generation(1.5);
            }
        });
    }
    for (auto& worker : workers)
        worker.join();
    const auto text  = metrics.render(0, false);
    const auto total = std::to_string(threads * iterations);
    const auto half  = std::to_string(threads * iterations / 2);
    CHECK_LINE(text, "sdcpp_requests_total{route=\"/sdapi/v1/txt2img\",code=\"200\"} " + half);
    CHECK_LINE(text, "sdcpp_requests_total{route=\"/sdapi/v1/txt2img\",code=\"429\"} " + half);
    CHECK_LINE(text, "sdcpp_images_total " + total);
    CHECK_LINE(text, "sdcpp_generation_seconds_bucket{le=\"2\"} " + total);
    CHECK_LINE(text, "sdcpp_generation_seconds_count " + total);
    CHECK_LINE(text, "sdcpp_generation_seconds_sum " + std::to_string(threads * iterations * 3 / 2));
    CHECK_LINE(text, "sdcpp_jobs_running 0");
}

int main() {
    test_empty_render();
    test_gauges();
    test_requests_by_route_and_code();
    test_histogram_is_cumulative_and_inclusive();
    test_concurrent_updates_are_exact();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::puts("sd-server metrics: all checks passed");
    return EXIT_SUCCESS;
}
