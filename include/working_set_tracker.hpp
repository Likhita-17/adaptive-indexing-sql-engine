#pragma once

#include <string>
#include <deque>
#include <unordered_map>

namespace engine {

/// Tracks column access in a sliding window for workload-based index decisions.
class WorkingSetTracker {
public:
    explicit WorkingSetTracker(std::size_t window_size);

    /// Record that a column was queried. Maintains window and frequency.
    void recordQuery(const std::string& column);

    /// True if column access count in the window is at least threshold.
    bool isHot(const std::string& column, int threshold) const;

private:
    std::size_t window_size_;
    std::deque<std::string> recent_columns_;
    std::unordered_map<std::string, int> frequency_;
};

} // namespace engine
