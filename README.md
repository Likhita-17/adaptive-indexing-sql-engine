# Workload-Aware Adaptive In-Memory Query Engine

A modular C++17 in-memory query engine with columnar storage, adaptive indexing, and result caching.

## Architecture

| Layer | Module | Responsibility |
|-------|--------|----------------|
| 1 | Query Parser | Parse SQL-like strings into `ParsedQuery` |
| 2 | Working Set Tracker | Track column/value access for workload inference |
| 3 | Adaptive Index Manager | Create and manage indexes based on workload |
| 4 | Execution Engine | Orchestrate execution, cache lookup, metrics |
| 5 | Column Store | In-memory columnar storage for single table |
| 6 | LRU Result Cache | Cache query results with LRU eviction |
| 7 | Metrics Collector | Collect timing, row counts, cache hit rate |

## Constraints

- In-memory only
- Columnar storage
- Single-table engine
- Clean modular classes
- No concurrency
- No disk simulation

## Project Structure

```
include/
  types.hpp              # Common types (Value, Row, QueryResult, etc.)
  query_parser.hpp       # QueryParser
  working_set_tracker.hpp
  adaptive_index_manager.hpp
  execution_engine.hpp
  column_store.hpp
  lru_result_cache.hpp
  metrics_collector.hpp
src/
  main.cpp
  query_parser.cpp
  working_set_tracker.cpp
  adaptive_index_manager.cpp
  execution_engine.cpp
  column_store.cpp
  lru_result_cache.cpp
  metrics_collector.cpp
CMakeLists.txt
```

## Build

```bash
mkdir build && cd build
cmake ..
cmake --build .
./engine
```

## Requirements

- CMake 3.14+
- C++17 compiler (GCC 7+, Clang 5+, MSVC 2017+)
