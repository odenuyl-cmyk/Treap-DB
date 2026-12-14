cmake_minimum_required(VERSION 4.1)
project(Treap_DB)

set(CMAKE_CXX_STANDARD 17)

include_directories(treaps)

add_executable(Treap_DB
        data/database.h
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
        data/table.h
        data/database.h)

add_executable(Table_test
        treaps/treap.h
        treaps/augtreap.h
        data/table.h
        tests/table_test.cpp)

add_executable(Database_test
        data/database.h
        data/table.h
        treaps/treap.h
        treaps/augtreap.h
        tests/database_test.cpp)
