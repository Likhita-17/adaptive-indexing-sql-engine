#pragma once

#include "types.hpp"
#include "query_parser.hpp"
#include "column_store.hpp"
#include "lru_result_cache.hpp"
#include "adaptive_index_manager.hpp"
#include "working_set_tracker.hpp"
#include "metrics_collector.hpp"
#include <memory>
#include <optional>
#include <vector>

namespace engine {

/// Orchestrates query execution: cache lookup, parsing, index selection,
/// plan execution, result materialization, and metrics/working-set updates.
class ExecutionEngine {
public:
    explicit ExecutionEngine(ColumnStore& store, std::size_t working_set_window = 1000); 
   
    /// Execute a query string and return the result
    QueryResult execute(const std::string& query);

    /// Execute an equality query: SELECT * WHERE column = value
    /// Returns vector of row indices that match the condition
    /// @throws std::invalid_argument if column does not exist
    std::vector<int> executeEqualityQuery(const std::string& column, const std::string& value);

    std::size_t getQueryCount() const { return query_count_; }
    std::size_t getIndexBuildCount() const { return index_build_count_; }
    bool isIndexingEnabled() const { return indexing_enabled_; }

    bool wasIndexUsedLastQuery() const { return last_used_index_; }
    bool wasColumnHotLastQuery() const { return last_hot_column_; }
    bool wasThrashingDetected() const { return last_thrashing_detected_; }

private:
    QueryResult execute_parsed(const ParsedQuery& parsed);
    QueryResult execute_select(const ParsedQuery& parsed);
    void execute_insert(const ParsedQuery& parsed);
    QueryResult execute_delete(const ParsedQuery& parsed);
    QueryResult execute_update(const ParsedQuery& parsed);
    QueryResult execute_drop_table(const ParsedQuery& parsed);
    void execute_create(const ParsedQuery& parsed);
    QueryResult execute_show_tables();
    QueryResult execute_describe(const ParsedQuery& parsed);
    QueryResult execute_explain(const ParsedQuery& parsed);

    void checkThrashingAndLog();

    ColumnStore* store_;
    AdaptiveIndexManager index_manager_;
    WorkingSetTracker working_set_;
    std::string table_name_;
    std::vector<std::string> column_order_;
    std::size_t query_count_ = 0;
    std::size_t index_build_count_ = 0;
    bool indexing_enabled_ = true;
    std::size_t indexing_cooldown_ = 0;

    bool last_used_index_ = false;
    bool last_hot_column_ = false;
    bool last_thrashing_detected_ = false;
};

} // namespace engine
