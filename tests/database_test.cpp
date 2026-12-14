#include <iostream>
#include <string>
#include <vector>

#include "../database/database.h"

bool checkKeys(const char* query, const std::vector<std::size_t>& actual,
               const std::vector<std::size_t>& expected) {
    if (actual == expected) return true;

    std::cerr << "FAIL: " << query << " returned [";
    for (std::size_t i = 0; i < actual.size(); ++i) {
        if (i != 0) std::cerr << ", ";
        std::cerr << actual[i];
    }
    std::cerr << "] instead of [";
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (i != 0) std::cerr << ", ";
        std::cerr << expected[i];
    }
    std::cerr << "]\n";
    return false;
}

int main() {
    Database db;

    db.createTable("People", {
        {"name", ColumnType::Text}, {"age", ColumnType::Integer},
        {"city", ColumnType::Text}, {"role", ColumnType::Text},
        {"salary", ColumnType::Real}
    }, {"age", "city", "salary"});
    db.createTable("IceCream", {
        {"flavor", ColumnType::Text}, {"price", ColumnType::Real},
        {"style", ColumnType::Text}, {"rating", ColumnType::Real},
        {"calories", ColumnType::Integer}
    }, {"flavor", "price", "style", "calories"});
    db.createTable("Companies", {
        {"name", ColumnType::Text}, {"industry", ColumnType::Text},
        {"city", ColumnType::Text}, {"employees", ColumnType::Integer},
        {"revenue", ColumnType::Real}
    }, {"industry", "city", "employees", "revenue"});

    Table& people = db.table("People");
    people.insert(1, Row{{std::string("Maya Chen"), 29, std::string("New York"), std::string("Engineer"), 112000.0}});
    people.insert(2, Row{{std::string("Noah Williams"), 34, std::string("Boston"), std::string("Designer"), 94000.0}});
    people.insert(3, Row{{std::string("Ava Robinson"), 34, std::string("New York"), std::string("Analyst"), 88000.0}});

    Table& iceCream = db.table("IceCream");
    iceCream.insert(101, Row{{std::string("Mint Chip"), 4.75, std::string("Dairy"), 4.6, 260}});
    iceCream.insert(102, Row{{std::string("Mango Sorbet"), 4.25, std::string("Dairy-free"), 4.4, 190}});
    iceCream.insert(104, Row{{std::string("Dark Chocolate"), 5.25, std::string("Dairy-free"), 4.7, 230}});
    iceCream.insert(105, Row{{std::string("Strawberry"), 4.50, std::string("Dairy"), 4.2, 240}});

    Table& companies = db.table("Companies");
    companies.insert(202, Row{{std::string("Harbor Health"), std::string("Healthcare"), std::string("Boston"), 2400, 780.0}});
    companies.insert(204, Row{{std::string("Cobalt Systems"), std::string("Technology"), std::string("New York"), 5100, 2100.0}});
    companies.insert(205, Row{{std::string("Evergreen Energy"), std::string("Energy"), std::string("Chicago"), 1300, 640.7}});
    companies.insert(212, Row{{std::string("Atlas Cloud"), std::string("Technology"), std::string("Boston"), 2200, 870.4}});

    if (!db.hasTable("People") || !db.hasTable("IceCream") || !db.hasTable("Companies")) {
        std::cerr << "FAIL: a created table was not found\n";
        return 1;
    }
    if (db.tableNames() != std::vector<std::string>{"Companies", "IceCream", "People"}) {
        std::cerr << "FAIL: tableNames did not return sorted names\n";
        return 1;
    }

    const Database& readOnlyDb = db;
    const Table& readOnlyPeople = readOnlyDb.table("People");
    if (readOnlyPeople.size() != 3 || readOnlyPeople.find(1) == nullptr ||
        readOnlyPeople.get(1, "age") == nullptr) {
        std::cerr << "FAIL: const table reads did not work\n";
        return 1;
    }

    if (!checkKeys("People city exact lookup",
                   people.findByIndex("city", std::string("New York")), {1, 3}) ||
        !checkKeys("People age range",
                   people.findByIndexRange("age", 30, 35), {2, 3}) ||
        !checkKeys("IceCream style exact lookup",
                   iceCream.findByIndex("style", std::string("Dairy-free")), {102, 104}) ||
        !checkKeys("IceCream price range",
                   iceCream.findByIndexRange("price", 4.25, 5.25), {102, 105, 101, 104}) ||
        !checkKeys("Companies industry exact lookup",
                   companies.findByIndex("industry", std::string("Technology")), {204, 212}) ||
        !checkKeys("Companies employee range",
                   companies.findByIndexRange("employees", 1000, 3000), {205, 212, 202})) {
        return 1;
    }

    // Indexes must reflect updates and erases as well as initial inserts.
    if (!people.update(3, Row{{std::string("Ava Robinson"), 36, std::string("Boston"),
                               std::string("Analyst"), 99000.0}}) ||
        !checkKeys("People city lookup after update",
                   people.findByIndex("city", std::string("New York")), {1}) ||
        !checkKeys("People age range after update",
                   people.findByIndexRange("age", 30, 35), {2})) {
        return 1;
    }

    if (!people.erase(1) ||
        !checkKeys("People city lookup after erase",
                   people.findByIndex("city", std::string("New York")), {})) {
        return 1;
    }

    if (!people.dropIndex("city") || people.dropIndex("city")) {
        std::cerr << "FAIL: dropIndex returned the wrong result\n";
        return 1;
    }
    people.createIndex("city");
    if (!checkKeys("People city lookup after index rebuild",
                   people.findByIndex("city", std::string("Boston")), {2, 3})) {
        return 1;
    }

    if (!db.dropTable("IceCream") || db.hasTable("IceCream")) {
        std::cerr << "FAIL: dropTable did not remove IceCream\n";
        return 1;
    }

    std::cout << "ALL DATABASE TESTS PASSED\n";
    std::cout << "Tables tested: People, IceCream, Companies\n";
    std::cout << "Indexed queries and index maintenance: passed\n";
    return 0;
}
