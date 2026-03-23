#include "metrics_collector.hpp"
#include <algorithm>

using namespace std;

namespace engine {

void MetricsCollector::record(const QueryMetrics& metrics) {
    recent_.push_back(metrics);
    total_queries_++;
    if (metrics.cache_hit) cache_hits_++;
    // TODO: Limit recent_ size
}

vector<MetricsCollector::QueryMetrics> MetricsCollector::get_recent(size_t n) const {
    auto start = recent_.size() > n ? recent_.end() - static_cast<ptrdiff_t>(n) : recent_.begin();
    return vector<QueryMetrics>(start, recent_.end());
}

MetricsCollector::AggregateStats MetricsCollector::get_aggregate_stats() const {
    AggregateStats stats{};
    stats.total_queries = total_queries_;
    stats.cache_hits = cache_hits_;
    stats.cache_hit_rate = total_queries_ > 0
        ? static_cast<double>(cache_hits_) / total_queries_
        : 0.0;
    return stats;
}

} // namespace engine
