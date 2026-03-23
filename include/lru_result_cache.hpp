#pragma once

#include "types.hpp"
#include <string>
#include <optional>
#include <cstddef>

namespace engine {

/// LRU cache for query results. Keyed by query string.
class LRUResultCache {
public:
    explicit LRUResultCache(std::size_t max_entries = 256);

    /// Look up cached result for query
    std::optional<QueryResult> get(const std::string& query_key);

    /// Store result for query
    void put(const std::string& query_key, QueryResult result);

    /// Clear all cached entries
    void clear();

    /// Current number of cached entries
    std::size_t size() const;

private:
    std::size_t max_entries_;
    // LRU data structure (list + unordered_map pattern)
};

} // namespace engine
