#include "column_store.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <sstream>

using namespace std;

namespace engine {

void ColumnStore::addColumn(const string& name, const string& type) {
    if (row_count_ > 0) {
        throw invalid_argument("Cannot add columns after rows have been inserted");
    }

    if (schema_.find(name) != schema_.end()) {
        throw invalid_argument("Column '" + name + "' already exists");
    }

    ColumnType column_type;
    if (type == "int") {
        column_type = ColumnType::Int;
        int_columns_[name] = vector<int>();
    } else if (type == "string") {
        column_type = ColumnType::String;
        string_columns_[name] = vector<string>();
    } else {
        throw invalid_argument("Invalid column type: '" + type + "'. Must be 'int' or 'string'");
    }

    schema_[name] = ColumnInfo{column_type, schema_.size()};
}

void ColumnStore::insertRow(const unordered_map<string, string>& row) {
    if (schema_.empty()) {
        throw invalid_argument("Schema not defined. Call addColumn() first");
    }

    // Validate all required columns are present
    for (const auto& [name, info] : schema_) {
        if (row.find(name) == row.end()) {
            throw invalid_argument("Missing column '" + name + "' in row");
        }
    }

    // Insert values into appropriate columns
    for (const auto& [name, value_str] : row) {
        auto schema_it = schema_.find(name);
        if (schema_it == schema_.end()) {
            throw invalid_argument("Unknown column '" + name + "'");
        }

        const auto& info = schema_it->second;
        if (info.type == ColumnType::Int) {
            int_columns_[name].push_back(parseInt(value_str));
        } else {
            string_columns_[name].push_back(value_str);
        }
    }

    row_count_++;
}

const vector<int>& ColumnStore::getIntColumn(const string& name) const {
    auto schema_it = schema_.find(name);
    if (schema_it == schema_.end()) {
        throw invalid_argument("Column '" + name + "' does not exist");
    }

    if (schema_it->second.type != ColumnType::Int) {
        throw invalid_argument("Column '" + name + "' is not an integer column");
    }

    auto col_it = int_columns_.find(name);
    if (col_it == int_columns_.end()) {
        throw runtime_error("Internal error: integer column '" + name + "' not found");
    }

    return col_it->second;
}

const vector<string>& ColumnStore::getStringColumn(const string& name) const {
    auto schema_it = schema_.find(name);
    if (schema_it == schema_.end()) {
        throw invalid_argument("Column '" + name + "' does not exist");
    }

    if (schema_it->second.type != ColumnType::String) {
        throw invalid_argument("Column '" + name + "' is not a string column");
    }

    auto col_it = string_columns_.find(name);
    if (col_it == string_columns_.end()) {
        throw runtime_error("Internal error: string column '" + name + "' not found");
    }

    return col_it->second;
}

size_t ColumnStore::getRowCount() const {
    return row_count_;
}

int ColumnStore::parseInt(const string& value) const {
    try {
        return stoi(value);
    } catch (const exception&) {
        throw invalid_argument("Cannot convert '" + value + "' to integer");
    }
}

void ColumnStore::deleteRow(size_t index) {
    if (index >= row_count_) {
        throw invalid_argument("Row index out of range");
    }
    for (auto& [name, col] : int_columns_) {
        col.erase(col.begin() + static_cast<ptrdiff_t>(index));
    }
    for (auto& [name, col] : string_columns_) {
        col.erase(col.begin() + static_cast<ptrdiff_t>(index));
    }
    row_count_--;
}

void ColumnStore::updateCell(size_t row_index, const string& column, const string& value) {
    if (row_index >= row_count_) {
        throw invalid_argument("Row index out of range");
    }
    auto schema_it = schema_.find(column);
    if (schema_it == schema_.end()) {
        throw invalid_argument("Column '" + column + "' does not exist");
    }
    if (schema_it->second.type == ColumnType::Int) {
        int_columns_[column][row_index] = parseInt(value);
    } else {
        string_columns_[column][row_index] = value;
    }
}

Row ColumnStore::getRow(size_t index, const vector<string>& column_order) const {
    if (index >= row_count_) {
        throw invalid_argument("Row index out of range");
    }
    Row row;
    for (const auto& col_name : column_order) {
        auto schema_it = schema_.find(col_name);
        if (schema_it == schema_.end()) continue;
        if (schema_it->second.type == ColumnType::Int) {
            row.push_back(static_cast<int64_t>(int_columns_.at(col_name)[index]));
        } else {
            row.push_back(string_columns_.at(col_name)[index]);
        }
    }
    return row;
}

bool ColumnStore::isIntColumn(const string& name) const {
    auto it = schema_.find(name);
    if (it == schema_.end()) return false;
    return it->second.type == ColumnType::Int;
}

vector<string> ColumnStore::getColumnOrder() const {
    vector<pair<size_t, string>> ordered;
    ordered.reserve(schema_.size());

    for (const auto& [name, info] : schema_) {
        ordered.emplace_back(info.index, name);
    }

    sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    vector<string> column_order;
    column_order.reserve(ordered.size());
    for (const auto& [idx, name] : ordered) {
        (void)idx;
        column_order.push_back(name);
    }

    return column_order;
}

void ColumnStore::saveTable(const string& table_name) const {
    if (table_name.empty()) {
        throw invalid_argument("Table name cannot be empty");
    }

    namespace fs = std::filesystem;
    const fs::path data_dir = fs::current_path() / "data";
    fs::create_directories(data_dir);

    const fs::path schema_path = data_dir / (table_name + ".schema");
    const fs::path csv_path = data_dir / (table_name + ".csv");

    ofstream schema_out(schema_path, ios::trunc);
    if (!schema_out.is_open()) {
        throw runtime_error("Failed to open schema file for writing: " + schema_path.string());
    }

    const auto column_order = getColumnOrder();
    for (const auto& col_name : column_order) {
        const auto& info = schema_.at(col_name);
        const string type = (info.type == ColumnType::Int) ? "int" : "string";
        schema_out << col_name << ',' << type << '\n';
    }

    ofstream csv_out(csv_path, ios::trunc);
    if (!csv_out.is_open()) {
        throw runtime_error("Failed to open data file for writing: " + csv_path.string());
    }

    for (size_t row = 0; row < row_count_; ++row) {
        for (size_t i = 0; i < column_order.size(); ++i) {
            const auto& col_name = column_order[i];
            const auto& info = schema_.at(col_name);

            if (info.type == ColumnType::Int) {
                csv_out << int_columns_.at(col_name)[row];
            } else {
                csv_out << string_columns_.at(col_name)[row];
            }

            if (i + 1 < column_order.size()) {
                csv_out << ',';
            }
        }
        csv_out << '\n';
    }
}

void ColumnStore::loadTable(const string& table_name) {
    if (table_name.empty()) {
        throw invalid_argument("Table name cannot be empty");
    }

    namespace fs = std::filesystem;
    const fs::path data_dir = fs::current_path() / "data";
    fs::create_directories(data_dir);

    const fs::path schema_path = data_dir / (table_name + ".schema");
    const fs::path csv_path = data_dir / (table_name + ".csv");

    ifstream schema_in(schema_path);
    if (!schema_in.is_open()) {
        throw runtime_error("Schema file not found: " + schema_path.string());
    }

    reset();

    string line;
    while (getline(schema_in, line)) {
        if (line.empty()) {
            continue;
        }

        string col_name;
        string col_type;
        stringstream ss(line);

        if (!getline(ss, col_name, ',') || !getline(ss, col_type)) {
            throw runtime_error("Invalid schema line: " + line);
        }

        addColumn(col_name, col_type);
    }

    ifstream csv_in(csv_path);
    if (!csv_in.is_open()) {
        return;
    }

    const auto column_order = getColumnOrder();

    while (getline(csv_in, line)) {
        if (line.empty()) {
            continue;
        }

        vector<string> values;
        string value;
        stringstream ss(line);
        while (getline(ss, value, ',')) {
            values.push_back(value);
        }

        if (values.size() != column_order.size()) {
            throw runtime_error("CSV row has unexpected number of values");
        }

        unordered_map<string, string> row;
        for (size_t i = 0; i < column_order.size(); ++i) {
            row[column_order[i]] = values[i];
        }

        insertRow(row);
    }
}

void ColumnStore::reset() {
    schema_.clear();
    int_columns_.clear();
    string_columns_.clear();
    row_count_ = 0;
}

} // namespace engine
