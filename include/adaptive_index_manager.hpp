#pragma once

#include "column_store.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace engine {

/// Maintains one index per column: value -> row indices.
/// Supports int and string columns (values stored as string keys).
class AdaptiveIndexManager {
public:
    AdaptiveIndexManager() = default;

    /// Build index for a column from the store (int or string column).
    void buildIndex(const std::string& column, const ColumnStore& store);

    /// Return row indices for (column, value). Empty if no index or value not found.
    std::vector<int> lookup(const std::string& column, const std::string& value) const;

    /// True if an index exists for the column.
    bool hasIndex(const std::string& column) const;

    /// Remove all indexes (used after DELETE/UPDATE to invalidate stale data).
    void clearAll();

private:
    /// column_name -> (value -> row_ids)
    std::unordered_map<std::string, std::unordered_map<std::string, std::vector<int>>> index_;
    std::unordered_set<std::string> indexed_columns_;
};

} // namespace engine
