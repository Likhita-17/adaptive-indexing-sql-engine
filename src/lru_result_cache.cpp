#include "lru_result_cache.hpp"
#include <list>
#include <unordered_map>

using namespace std;

namespace engine {

LRUResultCache::LRUResultCache(size_t max_entries)
    : max_entries_(max_entries) {}

optional<QueryResult> LRUResultCache::get(const string& query_key) {
    // TODO: Look up, move to front, return result
    (void)query_key;
    return nullopt;
}

void LRUResultCache::put(const string& query_key, QueryResult result) {
    // TODO: Evict if at capacity, insert/move to front
    (void)query_key;
    (void)result;
}

void LRUResultCache::clear() {
    // TODO: Clear all entries
}

size_t LRUResultCache::size() const {
    // TODO: Return current size
    return 0;
}

} // namespace engine
