
#include "execution_engine.hpp"
#include "column_store.hpp"
#include <iostream>
#include <string>

using namespace std;
using namespace engine;

static void write_json_string(ostream& os, const string& s) {
    os << '"';
    for (char c : s) {
        if (c == '"') os << "\\\"";
        else if (c == '\\') os << "\\\\";
        else os << c;
    }
    os << '"';
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cout.setf(std::ios::unitbuf);
    ColumnStore store;
    ExecutionEngine engine(store);

    string query;
    while (getline(cin, query)) {
        if (query.empty()) {
            continue;
        }

        try {
            QueryResult result = engine.execute(query);

            bool used_index = engine.wasIndexUsedLastQuery();
            bool hot_column = engine.wasColumnHotLastQuery();
            bool thrashing_detected = engine.wasThrashingDetected();

            cout << "{";

            // Column names
            cout << "\"columns\":[";
            for (size_t i = 0; i < result.column_names.size(); ++i) {
                write_json_string(cout, result.column_names[i]);
                if (i + 1 < result.column_names.size()) cout << ",";
            }
            cout << "],";

            // Rows
            cout << "\"rows\":[";
            for (size_t i = 0; i < result.rows.size(); ++i) {
                const auto& row = result.rows[i];
                cout << "[";
                for (size_t j = 0; j < row.size(); ++j) {
                    if (auto pval = get_if<int64_t>(&row[j])) {
                        cout << *pval;
                    } else if (auto dval = get_if<double>(&row[j])) {
                        cout << *dval;
                    } else if (auto sval = get_if<string>(&row[j])) {
                        write_json_string(cout, *sval);
                    }
                    if (j + 1 < row.size()) cout << ",";
                }
                cout << "]";
                if (i + 1 < result.rows.size()) cout << ",";
            }
            cout << "],";

            cout << "\"query_count\":" << engine.getQueryCount() << ",";
            cout << "\"index_build_count\":" << engine.getIndexBuildCount() << ",";
            cout << "\"indexing_enabled\":" << (engine.isIndexingEnabled() ? "true" : "false") << ",";
            cout << "\"used_index\":" << (used_index ? "true" : "false") << ",";
            cout << "\"hot_column\":" << (hot_column ? "true" : "false") << ",";
            cout << "\"thrashing_detected\":" << (thrashing_detected ? "true" : "false");

            cout << "}" << endl;
        } catch (const std::exception& e) {
            cerr << "Fatal query error: " << e.what() << endl;

            cout << "{"
                 << "\"columns\":[],"
                 << "\"rows\":[],"
                 << "\"query_count\":" << engine.getQueryCount() << ","
                 << "\"index_build_count\":" << engine.getIndexBuildCount() << ","
                 << "\"indexing_enabled\":" << (engine.isIndexingEnabled() ? "true" : "false") << ","
                 << "\"used_index\":false,"
                 << "\"hot_column\":false,"
                 << "\"thrashing_detected\":false"
                 << "}" << endl;

            continue;
        }
    }

    return 0;
}