#include "query_parser.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>

using namespace std;

namespace engine {

optional<ParsedQuery> QueryParser::parse(const string& query) {
    istringstream iss(query);
    vector<string> tokens;
    string token;
    while (iss >> token) {
        tokens.push_back(token);
    }

    if (tokens.empty()) {
        return nullopt;
    }

    string op = tokens[0];
    transform(op.begin(), op.end(), op.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

    ParsedQuery parsed;

    if (op == "select") {
        parsed.operation = ParsedQuery::Operation::Select;

        if (tokens.size() < 4) return nullopt;

        string from_kw = tokens[2];
        transform(from_kw.begin(), from_kw.end(), from_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
        if (from_kw != "from") return nullopt;

        parsed.table = tokens[3];

        // SELECT * FROM <table> WHERE <column> = <value>
        if (tokens.size() >= 8) {
            string where_kw = tokens[4];
            transform(where_kw.begin(), where_kw.end(), where_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

            if (where_kw == "where" && tokens[6] == "=") {
                parsed.column = tokens[5];
                parsed.value = tokens[7];
            }
        }

        // column/value stay empty for SELECT * FROM <table> (returns all rows)
        return parsed;
    }

    if (op == "insert") {
        parsed.operation = ParsedQuery::Operation::Insert;

        // Expect pattern:
        // INSERT INTO <table> VALUES (<v1>, <v2>, ...)
        if (tokens.size() >= 4) {
            string into_kw = tokens[1];
            transform(into_kw.begin(), into_kw.end(), into_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            if (into_kw != "into") {
                return nullopt;
            }

            parsed.table = tokens[2];

            // Find VALUES keyword
            size_t values_idx = string::npos;
            for (size_t i = 3; i < tokens.size(); ++i) {
                string t = tokens[i];
                transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
                if (t == "values") {
                    values_idx = i;
                    break;
                }
            }

            if (values_idx != string::npos && values_idx + 1 < tokens.size()) {
                // Reconstruct everything after VALUES to parse value list
                string rest;
                {
                    ostringstream oss;
                    for (size_t i = values_idx + 1; i < tokens.size(); ++i) {
                        if (i > values_idx + 1) {
                            oss << ' ';
                        }
                        oss << tokens[i];
                    }
                    rest = oss.str();
                }

                // Normalize separators: replace '(' ')' ',' with spaces
                for (char& ch : rest) {
                    if (ch == '(' || ch == ')' || ch == ',') {
                        ch = ' ';
                    }
                }

                istringstream vals_iss(rest);
                string val;
                while (vals_iss >> val) {
                    parsed.values.push_back(val);
                }
            }
        }

        return parsed;
    }

    if (op == "create") {
        parsed.operation = ParsedQuery::Operation::Create;

        // Expect pattern:
        // CREATE TABLE <table> (<col> <type>, <col> <type>, ...)
        if (tokens.size() >= 4) {
            string table_kw = tokens[1];
            transform(table_kw.begin(), table_kw.end(), table_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            if (table_kw != "table") {
                return nullopt;
            }

            parsed.table = tokens[2];

            // Reconstruct everything after the table name to parse column list
            string rest;
            {
                ostringstream oss;
                for (size_t i = 3; i < tokens.size(); ++i) {
                    if (i > 3) {
                        oss << ' ';
                    }
                    oss << tokens[i];
                }
                rest = oss.str();
            }

            // Normalize separators: replace '(' ')' ',' with spaces
            for (char& ch : rest) {
                if (ch == '(' || ch == ')' || ch == ',') {
                    ch = ' ';
                }
            }

            istringstream cols_iss(rest);
            string col_name;
            string col_type;
            while (cols_iss >> col_name >> col_type) {
                parsed.columns.emplace_back(col_name, col_type);
            }
        }

        return parsed;
    }

    if (op == "drop") {
        parsed.operation = ParsedQuery::Operation::DropTable;

        // Expect pattern:
        // DROP TABLE <table>
        if (tokens.size() >= 3) {
            string table_kw = tokens[1];
            transform(table_kw.begin(), table_kw.end(), table_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            if (table_kw != "table") {
                return nullopt;
            }

            parsed.table = tokens[2];
            return parsed;
        }

        return nullopt;
    }

    if (op == "delete") {
        parsed.operation = ParsedQuery::Operation::Delete;

        // DELETE FROM <table> WHERE <column> = <value>
        if (tokens.size() >= 7) {
            string from_kw = tokens[1];
            transform(from_kw.begin(), from_kw.end(), from_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

            string where_kw = tokens[3];
            transform(where_kw.begin(), where_kw.end(), where_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

            if (from_kw == "from" && where_kw == "where" && tokens[5] == "=") {
                parsed.table = tokens[2];
                parsed.column = tokens[4];
                parsed.value = tokens[6];
                return parsed;
            }
        }

        return nullopt;
    }

    if (op == "update") {
        parsed.operation = ParsedQuery::Operation::Update;

        // UPDATE <table> SET <set_col> = <set_val> WHERE <where_col> = <where_val>
        if (tokens.size() >= 10) {
            string set_kw = tokens[2];
            transform(set_kw.begin(), set_kw.end(), set_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

            string where_kw = tokens[6];
            transform(where_kw.begin(), where_kw.end(), where_kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });

            if (set_kw == "set" && tokens[4] == "=" && where_kw == "where" && tokens[8] == "=") {
                parsed.table = tokens[1];
                parsed.set_column = tokens[3];
                parsed.set_value = tokens[5];
                parsed.column = tokens[7];
                parsed.value = tokens[9];
                return parsed;
            }
        }

        return nullopt;
    }

    if (op == "show") {
        if (tokens.size() >= 2) {
            string kw = tokens[1];
            transform(kw.begin(), kw.end(), kw.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            if (kw == "tables") {
                parsed.operation = ParsedQuery::Operation::ShowTables;
                return parsed;
            }
        }
        return nullopt;
    }

    if (op == "describe" || op == "desc") {
        if (tokens.size() >= 2) {
            parsed.operation = ParsedQuery::Operation::Describe;
            parsed.table = tokens[1];
            return parsed;
        }
        return nullopt;
    }

    if (op == "explain") {
        // Re-join everything after EXPLAIN and parse it as a sub-query
        if (tokens.size() >= 2) {
            ostringstream oss;
            for (size_t i = 1; i < tokens.size(); ++i) {
                if (i > 1) oss << ' ';
                oss << tokens[i];
            }
            auto inner = parse(oss.str());
            if (inner) {
                parsed.operation = ParsedQuery::Operation::Explain;
                parsed.inner_query = std::make_shared<ParsedQuery>(*inner);
                return parsed;
            }
        }
        return nullopt;
    }

    parsed.operation = ParsedQuery::Operation::Invalid;
    return parsed;
}

} // namespace engine
