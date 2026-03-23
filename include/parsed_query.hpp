#pragma once

#include <memory>
#include <string>
#include <vector>
#include <utility>

namespace engine {

// Simple representation of a parsed SQL query.
struct ParsedQuery {
    enum class Operation {
        Select,
        Insert,
        Create,
        DropTable,
        Delete,
        Update,
        ShowTables,
        Describe,
        Explain,
        Invalid
    };

    Operation operation = Operation::Invalid;

    std::string table;
    std::string column;  // WHERE column (for SELECT)
    std::string value;   // WHERE value (for SELECT)

    // For CREATE TABLE: list of (column, type)
    std::vector<std::pair<std::string, std::string>> columns;

    // For INSERT INTO ... VALUES (...)
    std::vector<std::string> values;

    // For UPDATE ... SET <col> = <val>
    std::string set_column;
    std::string set_value;

    // For EXPLAIN: the inner query to analyse
    std::shared_ptr<ParsedQuery> inner_query;
};

} // namespace engine

