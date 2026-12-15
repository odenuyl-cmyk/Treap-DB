cmake_minimum_required(VERSION 4.1)
project(Treap_DB)

set(CMAKE_CXX_STANDARD 17)

include_directories(treaps)

include(FetchContent)
find_package(nlohmann_json 3.12.0 QUIET CONFIG)
if(NOT nlohmann_json_FOUND)
    FetchContent_Declare(nlohmann_json
            URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
            URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_executable(Treap_DB
        database/database.h
        storage/storage.h
        main.cpp)
target_link_libraries(Treap_DB PRIVATE nlohmann_json::nlohmann_json)

add_executable(Treap_verify
        treaps/treap.h
        tests/treap_test.cpp)

add_executable(Treap_benchmark
        treaps/treap.h
        tests/treap_benchmark.cpp)

add_executable(AugTreap_verify
        treaps/treap.h
        treaps/augtreap.h
        tests/augtreap_test.cpp
        database/table.h
        database/database.h
        storage/storage.h)

add_executable(Table_test
        treaps/treap.h
        treaps/augtreap.h
        database/table.h
        tests/table_test.cpp)
target_link_libraries(Table_test PRIVATE nlohmann_json::nlohmann_json)

add_executable(Database_test
        database/database.h
        database/table.h
        treaps/treap.h
        treaps/augtreap.h
        tests/database_test.cpp)
target_link_libraries(Database_test PRIVATE nlohmann_json::nlohmann_json)

add_executable(storage_test
        database/database.h
        database/table.h
        treaps/treap.h
        treaps/augtreap.h
        storage/storage.h
        tests/storage_test.cpp)
target_link_libraries(storage_test PRIVATE nlohmann_json::nlohmann_json)
