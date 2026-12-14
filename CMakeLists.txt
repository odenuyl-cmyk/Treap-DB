cmake_minimum_required(VERSION 4.1)
project(Treap_DB)

set(CMAKE_CXX_STANDARD 17)

include_directories(treaps)

add_executable(Treap_DB
        database/database.h
        storage/storage.h
        main.cpp)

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

add_executable(Database_test
        database/database.h
        database/table.h
        treaps/treap.h
        treaps/augtreap.h
        tests/database_test.cpp)
