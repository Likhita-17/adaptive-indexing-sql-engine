#pragma once

#include <string>
#include <cstdint>
#include <chrono>
#include <vector>

namespace engine {

/// Collects execution metrics for queries (timing, row counts, cache hits, etc.)
class MetricsCollector {
public:
    struct QueryMetrics {
        std::string query;
        std::chrono::microseconds duration;
        std::uint64_t rows_returned;
        bool cache_hit;
    };

    MetricsCollector() = default;

    /// Record metrics for a completed query
    void record(const QueryMetrics& metrics);

    /// Get recent query metrics
    std::vector<QueryMetrics> get_recent(std::size_t n = 10) const;

    /// Get aggregate stats (total queries, cache hit rate, etc.)
    struct AggregateStats {
        std::uint64_t total_queries;
        std::uint64_t cache_hits;
        double cache_hit_rate;
    };
    AggregateStats get_aggregate_stats() const;

private:
    std::vector<QueryMetrics> recent_;
    std::uint64_t total_queries_ = 0;
    std::uint64_t cache_hits_ = 0;
};

} // namespace engine
