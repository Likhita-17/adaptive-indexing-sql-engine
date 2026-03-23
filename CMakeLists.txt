cmake_minimum_required(VERSION 3.14)
project(adaptive_query_engine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(engine
    src/main.cpp
    src/query_parser.cpp
    src/working_set_tracker.cpp
    src/adaptive_index_manager.cpp
    src/execution_engine.cpp
    src/column_store.cpp
    src/lru_result_cache.cpp
    src/metrics_collector.cpp
)

target_include_directories(engine PRIVATE ${CMAKE_SOURCE_DIR}/include)
