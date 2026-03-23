#include "execution_engine.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <unordered_map>

using namespace std;

namespace engine {

ExecutionEngine::ExecutionEngine(ColumnStore& store, size_t working_set_window)
    : store_(&store), working_set_(working_set_window),
      query_count_(0), index_build_count_(0), indexing_enabled_(true) {
    namespace fs = std::filesystem;
    try {
                const fs::path data_dir = fs::current_path() / "data";
                cerr << "Loading table from: " << data_dir << endl;
        if (!fs::exists(data_dir) || !fs::is_directory(data_dir)) {
            return;
        }

        vector<string> tables;
        for (const auto& entry : fs::directory_iterator(data_dir)) {
            if (!entry.is_regular_file()) {
                continue;
            }

            const fs::path p = entry.path();
            if (p.extension() == ".schema") {
                tables.push_back(p.stem().string());
            }
        }

        if (tables.empty()) {
            return;
        }

        sort(tables.begin(), tables.end());
        table_name_ = tables.front();

        store_->loadTable(table_name_);
        column_order_ = store_->getColumnOrder();

        if (tables.size() > 1) {
            cerr << "Multiple persisted tables found. Loaded table: " << table_name_ << endl;
        }
    } catch (const exception& e) {
        cerr << "Persistence load warning: " << e.what() << endl;
    }
}


QueryResult ExecutionEngine::execute(const string& query) {
    QueryParser parser;
    auto parsed_opt = parser.parse(query);

    if (parsed_opt) {
        return execute_parsed(*parsed_opt);
    }

    // Fallback: simple "column value" format for backward compatibility
    istringstream iss(query);
    string column;
    string value;
    if (iss >> column >> value) {
        vector<int> row_ids = executeEqualityQuery(column, value);

        QueryResult result;
        result.column_names = {"row_id"};
        for (int id : row_ids) {
            Row row;
            row.push_back(static_cast<int64_t>(id));
            result.rows.push_back(std::move(row));
        }
        return result;
    }

    return QueryResult{};
}

QueryResult ExecutionEngine::execute_parsed(const ParsedQuery& parsed) {
    switch (parsed.operation) {
        case ParsedQuery::Operation::Select:
            return execute_select(parsed);
        case ParsedQuery::Operation::Insert:
            execute_insert(parsed);
            return QueryResult{};
        case ParsedQuery::Operation::Create:
            execute_create(parsed);
            return QueryResult{};
        case ParsedQuery::Operation::DropTable:
            return execute_drop_table(parsed);
        case ParsedQuery::Operation::Delete:
            return execute_delete(parsed);
        case ParsedQuery::Operation::Update:
            return execute_update(parsed);
        case ParsedQuery::Operation::ShowTables:
            return execute_show_tables();
        case ParsedQuery::Operation::Describe:
            return execute_describe(parsed);
        case ParsedQuery::Operation::Explain:
            return execute_explain(parsed);
        case ParsedQuery::Operation::Invalid:
        default:
            return QueryResult{};
    }
}

QueryResult ExecutionEngine::execute_select(const ParsedQuery& parsed) {
    QueryResult result;
    result.column_names = column_order_;

    if (parsed.column.empty()) {
        // SELECT * FROM <table> — return all rows
        size_t count = store_->getRowCount();
        for (size_t i = 0; i < count; ++i) {
            result.rows.push_back(store_->getRow(i, column_order_));
        }
    } else {
        // SELECT * FROM <table> WHERE <col> = <val>
        vector<int> row_ids = executeEqualityQuery(parsed.column, parsed.value);
        for (int id : row_ids) {
            result.rows.push_back(store_->getRow(static_cast<size_t>(id), column_order_));
        }
    }
    return result;
}

void ExecutionEngine::execute_insert(const ParsedQuery& parsed) {

    if (column_order_.empty()) {
        cerr << "Insert error: table schema not defined\n";
        return;
    }

    if (parsed.values.size() != column_order_.size()) {
        cerr << "Insert error: value count does not match schema\n";
        return;
    }

    unordered_map<string,string> row;

    for (size_t i = 0; i < column_order_.size(); ++i) {
        row[column_order_[i]] = parsed.values[i];
    }

    try {
        store_->insertRow(row);
        const string target_table = !parsed.table.empty() ? parsed.table : table_name_;
        if (!target_table.empty()) {
            table_name_ = target_table;
            store_->saveTable(table_name_);
        }
    } catch (const exception& e) {
        cerr << "Insert error: " << e.what() << endl;
    }
}
QueryResult ExecutionEngine::execute_delete(const ParsedQuery& parsed) {
    vector<int> row_ids = executeEqualityQuery(parsed.column, parsed.value);

    // Delete in reverse order so indices stay valid
    sort(row_ids.rbegin(), row_ids.rend());
    for (int id : row_ids) {
        store_->deleteRow(static_cast<size_t>(id));
    }

    // Invalidate all indexes (row indices shifted)
    index_manager_.clearAll();

    const string target_table = !parsed.table.empty() ? parsed.table : table_name_;
    if (!target_table.empty()) {
        table_name_ = target_table;
        try {
            store_->saveTable(table_name_);
        } catch (const exception& e) {
            cerr << "Persistence save error: " << e.what() << endl;
        }
    }

    QueryResult result;
    result.column_names = {"affected_rows"};
    Row r;
    r.push_back(static_cast<int64_t>(row_ids.size()));
    result.rows.push_back(std::move(r));
    return result;
}

QueryResult ExecutionEngine::execute_update(const ParsedQuery& parsed) {
    vector<int> row_ids = executeEqualityQuery(parsed.column, parsed.value);

    for (int id : row_ids) {
        store_->updateCell(static_cast<size_t>(id), parsed.set_column, parsed.set_value);
    }

    // Invalidate all indexes (values changed)
    index_manager_.clearAll();

    const string target_table = !parsed.table.empty() ? parsed.table : table_name_;
    if (!target_table.empty()) {
        table_name_ = target_table;
        try {
            store_->saveTable(table_name_);
        } catch (const exception& e) {
            cerr << "Persistence save error: " << e.what() << endl;
        }
    }

    QueryResult result;
    result.column_names = {"affected_rows"};
    Row r;
    r.push_back(static_cast<int64_t>(row_ids.size()));
    result.rows.push_back(std::move(r));
    return result;
}

QueryResult ExecutionEngine::execute_drop_table(const ParsedQuery& parsed) {
    QueryResult result;
    result.column_names = {"status"};

    if (parsed.table.empty()) {
        Row r;
        r.push_back(string("Table name cannot be empty"));
        result.rows.push_back(std::move(r));
        return result;
    }

    namespace fs = std::filesystem;
    const fs::path data_dir = fs::current_path() / "data";
    fs::create_directories(data_dir);
    const fs::path schema_path = data_dir / (parsed.table + ".schema");
    const fs::path csv_path = data_dir / (parsed.table + ".csv");

    bool removed_any = false;
    try {
        removed_any = fs::remove(schema_path) || removed_any;
        removed_any = fs::remove(csv_path) || removed_any;
    } catch (const std::exception& e) {
        Row r;
        r.push_back(string("Drop table failed: ") + e.what());
        result.rows.push_back(std::move(r));
        return result;
    }

    if (!removed_any) {
        Row r;
        r.push_back(string("Table not found"));
        result.rows.push_back(std::move(r));
        return result;
    }

    if (table_name_ == parsed.table) {
        store_->reset();
        column_order_.clear();
        table_name_.clear();
    }

    // Dropping a table invalidates any indexes/workload state tied to prior rows.
    index_manager_.clearAll();

    Row r;
    r.push_back(string("Table dropped successfully"));
    result.rows.push_back(std::move(r));
    return result;
}

void ExecutionEngine::execute_create(const ParsedQuery& parsed) {
    // CREATE TABLE <table> (<col> <type>, ...)
    table_name_ = parsed.table;
    column_order_.clear();
    for (const auto& col : parsed.columns) {
        const std::string& name = col.first;
        const std::string& type = col.second;
        try {
            store_->addColumn(name, type);
        } catch (const exception& e) {
            cerr << "Create error: " << e.what() << endl;
        }
        column_order_.push_back(name);
    }
}

vector<int> ExecutionEngine::executeEqualityQuery(const string& column, const string& value) {
    // Per-query bookkeeping
    query_count_++;
    last_used_index_ = false;
    last_hot_column_ = false;
    last_thrashing_detected_ = false;

    // Cooldown: count down and re-enable indexing when it expires
    if (!indexing_enabled_ && indexing_cooldown_ > 0) {
        indexing_cooldown_--;
        if (indexing_cooldown_ == 0) {
            indexing_enabled_ = true;
            cerr << "Re-enabling adaptive indexing after cooldown" << endl;
        }
    }

    working_set_.recordQuery(column);
    const bool is_hot = working_set_.isHot(column, 3);
    last_hot_column_ = is_hot;

    // Fast path: existing index
    if (index_manager_.hasIndex(column)) {
        cerr << "Using INDEX for column: " << column << endl;
        last_used_index_ = true;
        checkThrashingAndLog();
        return index_manager_.lookup(column, value);
    }

    vector<int> matching_rows;

    // Try integer column path
    try {
        const auto& int_column = store_->getIntColumn(column);

        int target_value;
        try {
            target_value = stoi(value);
        } catch (...) {
            cerr << "Query error: invalid integer value '" << value
                 << "' for column '" << column << "'" << endl;
            checkThrashingAndLog();
            return {};
        }

        for (size_t i = 0; i < int_column.size(); ++i) {
            if (int_column[i] == target_value) {
                matching_rows.push_back(static_cast<int>(i));
            }
        }

        if (indexing_enabled_ && is_hot && !index_manager_.hasIndex(column)) {
            cerr << "HOT column detected: " << column << endl;
            cerr << "Building INDEX due to workload" << endl;
            index_manager_.buildIndex(column, *store_);
            index_build_count_++;
        }

        checkThrashingAndLog();
        return matching_rows;

    } catch (const std::exception&) {
        // Not an int column or doesn't exist; fall through to try string column
    }

    // Try string column path
    try {
        const auto& string_column = store_->getStringColumn(column);

        for (size_t i = 0; i < string_column.size(); ++i) {
            if (string_column[i] == value) {
                matching_rows.push_back(static_cast<int>(i));
            }
        }

        if (indexing_enabled_ && is_hot && !index_manager_.hasIndex(column)) {
            cerr << "HOT column detected: " << column << endl;
            cerr << "Building INDEX due to workload" << endl;
            index_manager_.buildIndex(column, *store_);
            index_build_count_++;
        }

        checkThrashingAndLog();
        return matching_rows;

    } catch (const std::exception& e) {
        // Column does not exist as int or string
        cerr << "Query error: " << e.what() << endl;
        checkThrashingAndLog();
        return {};
    }
}

QueryResult ExecutionEngine::execute_show_tables() {
    QueryResult result;
    result.column_names = {"table_name"};

    namespace fs = std::filesystem;
    const fs::path data_dir = fs::current_path() / "data";
    fs::create_directories(data_dir);

    try {
        if (!fs::exists(data_dir) || !fs::is_directory(data_dir)) {
            return result;
        }

        vector<string> tables;
        for (const auto& entry : fs::directory_iterator(data_dir)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const fs::path p = entry.path();
            if (p.extension() == ".schema") {
                tables.push_back(p.stem().string());
            }
        }

        sort(tables.begin(), tables.end());
        for (const auto& table : tables) {
            Row r;
            r.push_back(table);
            result.rows.push_back(std::move(r));
        }
    } catch (const std::exception& e) {
        cerr << "Show tables error: " << e.what() << endl;
    }

    return result;
}

QueryResult ExecutionEngine::execute_describe(const ParsedQuery& parsed) {
    (void)parsed;  // single-table engine; column_order_ is the schema
    QueryResult result;
    result.column_names = {"column_name", "type"};
    for (const auto& col : column_order_) {
        Row r;
        r.push_back(col);
        r.push_back(store_->isIntColumn(col) ? string("int") : string("string"));
        result.rows.push_back(std::move(r));
    }
    return result;
}

QueryResult ExecutionEngine::execute_explain(const ParsedQuery& parsed) {
    QueryResult result;
    result.column_names = {"operator", "column", "index_used", "indexing_enabled"};

    if (parsed.inner_query && parsed.inner_query->operation == ParsedQuery::Operation::Select
        && !parsed.inner_query->column.empty()) {
        const string& col = parsed.inner_query->column;
        bool has_idx = index_manager_.hasIndex(col);
        Row r;
        r.push_back(has_idx ? string("Index Scan") : string("Full Scan"));
        r.push_back(col);
        r.push_back(has_idx ? string("true") : string("false"));
        r.push_back(indexing_enabled_ ? string("true") : string("false"));
        result.rows.push_back(std::move(r));
    }
    return result;
}

void ExecutionEngine::checkThrashingAndLog() {
    
    double ratio =
        query_count_ > 0
        ? static_cast<double>(index_build_count_) / query_count_
        : 0.0;

    cerr << "Indexing "
         << (indexing_enabled_ ? "enabled" : "disabled")
         << ", ratio=" << ratio << endl;

    bool thrashing = false;
    if (ratio > 0.3 && query_count_ > 10 && indexing_enabled_) {
        cerr << "Thrashing detected — disabling adaptive indexing for 20 queries\n";
        indexing_enabled_ = false;
        indexing_cooldown_ = 20;
        thrashing = true;
    }

    last_thrashing_detected_ = thrashing;
}

} // namespace engine
