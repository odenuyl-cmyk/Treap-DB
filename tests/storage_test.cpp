#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "../storage/storage.h"

int main() {
    const std::string databaseName = "StorageTest";
    std::error_code error;
    std::filesystem::remove_all(storage_path / databaseName, error);
    if (error) {
        std::cerr << "FAIL: could not clear test storage: " << error.message() << '\n';
        return 1;
    }

    Database db;
    Storage::enableStorage(databaseName, db);
    db.createTable("People", {
        {"name", ColumnType::Text}, {"age", ColumnType::Integer},
        {"city", ColumnType::Text}
    }, {"age", "city"});
    db.createTable("Companies", {
        {"name", ColumnType::Text}, {"employees", ColumnType::Integer}
    }, {"employees"});

    Table& people = db.table("People");
    people.insert(1, Row{{std::string("Maya Chen"), 29, std::string("New York")}});
    people.insert(2, Row{{std::string("Noah Williams"), 34, std::string("Boston")}});
    people.insert(3, Row{{std::string("Ava Robinson"), 34, std::string("New York")}});
    people.update(2, Row{{std::string("Noah Williams"), 35, std::string("Boston")}});
    people.erase(1);
    db.table("Companies").insert(10, Row{{std::string("Northstar Labs"), 850}});

    if (!std::filesystem::exists(storage_path / databaseName / "People.json") ||
        !std::filesystem::exists(storage_path / databaseName / "Companies.json")) {
        std::cerr << "FAIL: table JSON files were not created\n";
        return 1;
    }

    Database loaded = Storage::loadDatabase(databaseName);
    if (loaded.tableNames() != std::vector<std::string>{"Companies", "People"} ||
        loaded.table("People").size() != 2 || loaded.table("Companies").size() != 1) {
        std::cerr << "FAIL: tables or rows did not reload\n";
        return 1;
    }

    Table& loadedPeople = loaded.table("People");
    const Value* age = loadedPeople.get(2, "age");
    const Row* erasedRow = loadedPeople.find(1);
    if (age == nullptr || !std::holds_alternative<int>(*age) || std::get<int>(*age) != 35 ||
        erasedRow != nullptr ||
        loadedPeople.findByIndex("city", std::string("New York")) != std::vector<std::size_t>{3} ||
        loadedPeople.findByIndexRange("age", 30, 40) != std::vector<std::size_t>{3, 2}) {
        std::cerr << "FAIL: restored values or indexes are incorrect\n";
        return 1;
    }

    // Changes made after loading should also be saved and visible on the next load.
    loadedPeople.insert(4, Row{{std::string("Liam Garcia"), 41, std::string("Austin")}});
    loadedPeople.update(3, Row{{std::string("Ava Robinson"), 36, std::string("Boston")}});
    loadedPeople.erase(2);
    Database reloaded = Storage::loadDatabase(databaseName);
    if (reloaded.table("People").size() != 2 || reloaded.table("People").find(2) != nullptr ||
        reloaded.table("People").get(3, "age") == nullptr ||
        std::get<int>(*reloaded.table("People").get(3, "age")) != 36 ||
        reloaded.table("People").findByIndex("city", std::string("Austin")) != std::vector<std::size_t>{4}) {
        std::cerr << "FAIL: post-load changes were not persisted correctly\n";
        return 1;
    }

    if (!reloaded.dropTable("Companies") || reloaded.hasTable("Companies")) {
        std::cerr << "FAIL: database table removal did not work\n";
        return 1;
    }

    std::cout << "ALL STORAGE TESTS PASSED\n";
    std::cout << "Save/load, row CRUD, indexes, and database table operations: passed\n";
    return 0;
}
