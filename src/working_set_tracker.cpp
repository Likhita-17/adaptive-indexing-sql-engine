#include "working_set_tracker.hpp"

using namespace std;

namespace engine {

WorkingSetTracker::WorkingSetTracker(size_t window_size)
    : window_size_(window_size) {}

void WorkingSetTracker::recordQuery(const string& column) {
    recent_columns_.push_back(column);
    frequency_[column]++;

    if (recent_columns_.size() > window_size_) {
        string oldest = recent_columns_.front();
        recent_columns_.pop_front();
        auto it = frequency_.find(oldest);
        if (it != frequency_.end()) {
            it->second--;
            if (it->second <= 0)
                frequency_.erase(it);
        }
    }
}

bool WorkingSetTracker::isHot(const string& column, int threshold) const {
    auto it = frequency_.find(column);
    if (it == frequency_.end())
        return false;
    return it->second >= threshold;
}

} // namespace engine
