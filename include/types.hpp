#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <variant>
#include <optional>

namespace engine {

// Common data types for column values
using Value = std::variant<int64_t, double, std::string>;

// Column metadata
struct ColumnDef {
    std::string name;
    enum class Type { Int, Double, String } type;
};

// Single row representation (sparse/positional)
using Row = std::vector<Value>;

// Result set from a query
struct QueryResult {
    std::vector<std::string> column_names;
    std::vector<Row> rows;
};

} // namespace engine
