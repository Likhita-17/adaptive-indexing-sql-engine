#pragma once

#include "parsed_query.hpp"
#include <string>
#include <optional>

namespace engine {

class QueryParser {
public:
    QueryParser() = default;

    /// Parse a SQL text into a ParsedQuery.
    /// Returns std::nullopt if the text does not match any supported pattern.
    std::optional<ParsedQuery> parse(const std::string& query);
};

} // namespace engine
