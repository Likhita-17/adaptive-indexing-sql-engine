#pragma once

#include "types.hpp"
#include <string>
#include <vector>
#include <unordered_map>

namespace engine {

/// In-memory columnar storage for a single table.
/// Each column is stored as a contiguous vector of values.
class ColumnStore {
public:
    ColumnStore() = default;

    /// Add a column to the schema. Must be called before inserting rows.
    /// @param name Column name
    /// @param type Column type: "int" or "string"
    /// @throws std::invalid_argument if type is not "int" or "string"
    void addColumn(const std::string& name, const std::string& type);

    /// Insert a row. All columns in the schema must be present.
    /// @param row Map of column names to string values
    /// @throws std::invalid_argument if schema not defined or columns missing
    void insertRow(const std::unordered_map<std::string, std::string>& row);

    /// Get integer column by name
    /// @throws std::invalid_argument if column doesn't exist or is not an integer column
    const std::vector<int>& getIntColumn(const std::string& name) const;

    /// Get string column by name
    /// @throws std::invalid_argument if column doesn't exist or is not a string column
    const std::vector<std::string>& getStringColumn(const std::string& name) const;

    /// Get the number of rows stored
    size_t getRowCount() const;

    /// Delete a row by index. Shifts subsequent rows.
    void deleteRow(size_t index);

    /// Update a single cell value.
    void updateCell(size_t row_index, const std::string& column, const std::string& value);

    /// Materialise a full row as a vector of Value.
    Row getRow(size_t index, const std::vector<std::string>& column_order) const;

    /// Check whether a column is an integer column.
    bool isIntColumn(const std::string& name) const;

    /// Persist table schema and rows to disk under data/<table>.schema and data/<table>.csv.
    void saveTable(const std::string& table_name) const;

    /// Load table schema and rows from disk from data/<table>.schema and data/<table>.csv.
    void loadTable(const std::string& table_name);

    /// Return schema column order as defined when columns were created.
    std::vector<std::string> getColumnOrder() const;

    /// Clear all loaded schema and data.
    void reset();

private:
    enum class ColumnType { Int, String };

    struct ColumnInfo {
        ColumnType type;
        size_t index;
    };

    std::unordered_map<std::string, ColumnInfo> schema_;
    std::unordered_map<std::string, std::vector<int>> int_columns_;
    std::unordered_map<std::string, std::vector<std::string>> string_columns_;
    size_t row_count_ = 0;

    /// Convert string to integer
    int parseInt(const std::string& value) const;
};

} // namespace engine
