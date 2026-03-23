#include "adaptive_index_manager.hpp"
#include <stdexcept>

using namespace std;

namespace engine {

void AdaptiveIndexManager::buildIndex(const string& column, const ColumnStore& store) {
    index_.erase(column);
    indexed_columns_.erase(column);

    try {
        const auto& int_column = store.getIntColumn(column);
        auto& value_to_rows = index_[column];
        for (size_t i = 0; i < int_column.size(); ++i) {
            string key = to_string(int_column[i]);
            value_to_rows[key].push_back(static_cast<int>(i));
        }
        indexed_columns_.insert(column);
        return;
    } catch (const invalid_argument&) {
        // Not an int column, try string
    }

    try {
        const auto& string_column = store.getStringColumn(column);
        auto& value_to_rows = index_[column];
        for (size_t i = 0; i < string_column.size(); ++i) {
            const string& key = string_column[i];
            value_to_rows[key].push_back(static_cast<int>(i));
        }
        indexed_columns_.insert(column);
    } catch (const invalid_argument&) {
        // Column does not exist or wrong type; leave index empty
    }
}

vector<int> AdaptiveIndexManager::lookup(const string& column, const string& value) const {
    if (!hasIndex(column))
        return {};

    auto col_it = index_.find(column);
    if (col_it == index_.end())
        return {};

    const auto& value_map = col_it->second;
    auto val_it = value_map.find(value);
    if (val_it == value_map.end())
        return {};

    return val_it->second;
}

bool AdaptiveIndexManager::hasIndex(const string& column) const {
    return indexed_columns_.find(column) != indexed_columns_.end();
}

void AdaptiveIndexManager::clearAll() {
    index_.clear();
    indexed_columns_.clear();
}

} // namespace engine
