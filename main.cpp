#include <iostream>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "database/database.h"
#include "../storage/storage.h"

void printMatches(Table& table, const std::vector<std::size_t>& keys) {
    for (std::size_t key : keys) {
        const Row* row = table.find(key);
        if (row == nullptr) continue;

        const std::vector<Column>& columns = table.schema().columns;
        std::cout << "  " << key << ": ";
        for (std::size_t i = 0; i < row->values.size(); ++i) {
            if (i != 0) std::cout << ", ";
            std::cout << columns[i].name << '=';
            std::visit([](const auto& value) { std::cout << value; }, row->values[i]);
        }
        std::cout << '\n';
    }
    std::cout << '\n';
}

void printAggregate(const std::string& query, const Table& table, const std::string& column, const Value& low, const Value& high) {
    const IndexAggregate result = table.aggregateByIndexRange(column, low, high);

    std::cout << query << "\n"
              << "  count: " << result.count << "\n"
              << "  sum: ";
    if (const auto* integerSum = std::get_if<std::int64_t>(&result.sum)) {
        std::cout << *integerSum;
    } else if (const auto* realSum = std::get_if<double>(&result.sum)) {
        std::cout << *realSum;
    } else {
        std::cout << "n/a for text columns";
    }

    std::cout << "\n  average: ";
    if (const std::optional<double> average = result.average()) {
        std::cout << *average;
    } else {
        std::cout << "n/a";
    }

    std::cout << "\n  minimum: ";
    if (result.minimum) {
        std::visit([](const auto& value) { std::cout << value; }, *result.minimum);
    } else {
        std::cout << "n/a (empty range)";
    }

    std::cout << "\n  maximum: ";
    if (result.maximum) {
        std::visit([](const auto& value) { std::cout << value; }, *result.maximum);
    } else {
        std::cout << "n/a (empty range)";
    }
    std::cout << "\n\n";
}

int main() {
    Database db = Storage::loadDatabase("Test2");

    // db.createTable("People", {
    //     {"name", ColumnType::Text},
    //     {"age", ColumnType::Integer},
    //     {"city", ColumnType::Text},
    //     {"role", ColumnType::Text},
    //     {"salary", ColumnType::Real}
    // }, {"age", "city", "salary"});
    //
    // db.createTable("IceCream", {
    //     {"flavor", ColumnType::Text},
    //     {"price", ColumnType::Real},
    //     {"style", ColumnType::Text},
    //     {"rating", ColumnType::Real},
    //     {"calories", ColumnType::Integer}
    // }, {"flavor", "price", "style", "calories"});
    //
    // db.createTable("Companies", {
    //     {"name", ColumnType::Text},
    //     {"industry", ColumnType::Text},
    //     {"city", ColumnType::Text},
    //     {"employees", ColumnType::Integer},
    //     {"revenue", ColumnType::Real}
    // }, {"industry", "city", "employees", "revenue"});
    //
    Table& people = db.table("People");
    // people.insert(1, Row{{std::string("Maya Chen"), 29, std::string("New York"), std::string("Engineer"), 112000.0}});
    // people.insert(2, Row{{std::string("Noah Williams"), 34, std::string("Boston"), std::string("Designer"), 94000.0}});
    // people.insert(3, Row{{std::string("Ava Robinson"), 34, std::string("New York"), std::string("Analyst"), 88000.0}});
    // people.insert(4, Row{{std::string("Liam Garcia"), 41, std::string("Austin"), std::string("Engineer"), 126000.0}});
    // people.insert(5, Row{{std::string("Sofia Patel"), 27, std::string("Seattle"), std::string("Product Manager"), 118000.0}});
    // people.insert(6, Row{{std::string("Ethan Brooks"), 38, std::string("Boston"), std::string("Engineer"), 121000.0}});
    // people.insert(7, Row{{std::string("Isabella Rivera"), 31, std::string("Miami"), std::string("Teacher"), 67000.0}});
    // people.insert(8, Row{{std::string("Lucas Martin"), 45, std::string("Chicago"), std::string("Analyst"), 103000.0}});
    // people.insert(9, Row{{std::string("Zoe Kim"), 25, std::string("Seattle"), std::string("Designer"), 82000.0}});
    // people.insert(10, Row{{std::string("Mateo Clark"), 36, std::string("Austin"), std::string("Product Manager"), 132000.0}});
    // people.insert(11, Row{{std::string("Nina Shah"), 30, std::string("New York"), std::string("Teacher"), 71000.0}});
    // people.insert(12, Row{{std::string("Owen Lee"), 52, std::string("Chicago"), std::string("Engineer"), 145000.0}});
    // people.insert(13, Row{{std::string("Layla Davis"), 33, std::string("Miami"), std::string("Analyst"), 97000.0}});
    // people.insert(14, Row{{std::string("Elijah Wilson"), 28, std::string("Boston"), std::string("Designer"), 90000.0}});
    // people.insert(15, Row{{std::string("Grace Nguyen"), 40, std::string("Seattle"), std::string("Engineer"), 137000.0}});
    //
    Table& iceCream = db.table("IceCream");
    // iceCream.insert(101, Row{{std::string("Mint Chip"), 4.75, std::string("Dairy"), 4.6, 260}});
    // iceCream.insert(102, Row{{std::string("Mango Sorbet"), 4.25, std::string("Dairy-free"), 4.4, 190}});
    // iceCream.insert(103, Row{{std::string("Vanilla Bean"), 5.50, std::string("Dairy"), 4.8, 280}});
    // iceCream.insert(104, Row{{std::string("Dark Chocolate"), 5.25, std::string("Dairy-free"), 4.7, 230}});
    // iceCream.insert(105, Row{{std::string("Strawberry"), 4.50, std::string("Dairy"), 4.2, 240}});
    // iceCream.insert(106, Row{{std::string("Pistachio"), 6.00, std::string("Dairy"), 4.9, 290}});
    // iceCream.insert(107, Row{{std::string("Lemon Sorbet"), 4.00, std::string("Dairy-free"), 4.1, 170}});
    // iceCream.insert(108, Row{{std::string("Coffee Toffee"), 5.75, std::string("Dairy"), 4.5, 310}});
    // iceCream.insert(109, Row{{std::string("Coconut"), 4.95, std::string("Dairy-free"), 4.3, 220}});
    // iceCream.insert(110, Row{{std::string("Cookies and Cream"), 5.25, std::string("Dairy"), 4.7, 320}});
    // iceCream.insert(111, Row{{std::string("Peach Sorbet"), 4.50, std::string("Dairy-free"), 4.2, 180}});
    // iceCream.insert(112, Row{{std::string("Salted Caramel"), 5.50, std::string("Dairy"), 4.8, 300}});
    //
    Table& companies = db.table("Companies");
    // companies.insert(201, Row{{std::string("Northstar Labs"), std::string("Technology"), std::string("Seattle"), 850, 420.5}});
    // companies.insert(202, Row{{std::string("Harbor Health"), std::string("Healthcare"), std::string("Boston"), 2400, 780.0}});
    // companies.insert(203, Row{{std::string("Juniper Foods"), std::string("Food"), std::string("Austin"), 620, 155.2}});
    // companies.insert(204, Row{{std::string("Cobalt Systems"), std::string("Technology"), std::string("New York"), 5100, 2100.0}});
    // companies.insert(205, Row{{std::string("Evergreen Energy"), std::string("Energy"), std::string("Chicago"), 1300, 640.7}});
    // companies.insert(206, Row{{std::string("Brightpath Health"), std::string("Healthcare"), std::string("Seattle"), 1750, 520.3}});
    // companies.insert(207, Row{{std::string("Redwood Robotics"), std::string("Technology"), std::string("Austin"), 430, 98.6}});
    // companies.insert(208, Row{{std::string("Bluebird Markets"), std::string("Finance"), std::string("New York"), 3200, 1350.0}});
    // companies.insert(209, Row{{std::string("Cedar Grove Dairy"), std::string("Food"), std::string("Boston"), 780, 244.8}});
    // companies.insert(210, Row{{std::string("Solstice Power"), std::string("Energy"), std::string("Austin"), 950, 390.1}});
    // companies.insert(211, Row{{std::string("Meridian Medical"), std::string("Healthcare"), std::string("Chicago"), 4100, 1620.0}});
    companies.erase(213);

    std::cout << "People in New York:\n";
    printMatches(people, people.findByIndex("city", std::string("New York")));
    std::cout << "People ages 30 through 40:\n";
    printMatches(people, people.findByIndexRange("age", 30, 40));
    printAggregate("Age aggregates for 30 through 40:", people, "age", 30, 40);
    std::cout << "People earning $100,000 through $130,000:\n";
    printMatches(people, people.findByIndexRange("salary", 100000.0, 130000.0));
    printAggregate("Salary aggregates for $100,000 through $130,000:", people, "salary", 100000.0, 130000.0);

    std::cout << "Dairy-free ice cream:\n";
    printMatches(iceCream, iceCream.findByIndex("style", std::string("Dairy-free")));
    std::cout << "Ice cream priced from $4.50 through $5.50:\n";
    printMatches(iceCream, iceCream.findByIndexRange("price", 4.50, 5.50));
    std::cout << "Ice cream with 200 through 280 calories:\n";
    printMatches(iceCream, iceCream.findByIndexRange("calories", 200, 280));
    printAggregate("Calorie aggregates for 200 through 280:", iceCream, "calories", 200, 280);
    printAggregate("Flavor range aggregates from C through M:", iceCream, "flavor", std::string("C"), std::string("N"));

    std::cout << "Technology companies:\n";
    printMatches(companies, companies.findByIndex("industry", std::string("Technology")));
    std::cout << "Companies with 1,000 through 3,000 employees:\n";
    printMatches(companies, companies.findByIndexRange("employees", 1000, 3000));
    printAggregate("Employee aggregates for 1,000 through 3,000:", companies, "employees", 1000, 3000);
    std::cout << "Companies with revenue from 500 through 1,500 million:\n";
    printMatches(companies, companies.findByIndexRange("revenue", 500.0, 1500.0));
    printAggregate("Revenue aggregates from 500 through 1,500 million:", companies, "revenue", 500.0, 1500.0);
    std::cout << "Companies with revenue over 1,500 million:\n";
    printMatches(companies, companies.findByIndexRange("revenue", 1500.0, 100000.0));
    printAggregate("Revenue aggregates above 1,500 million:", companies, "revenue", 1500.0, 100000.0);

    std::cout << "Tables in database:\n";
    for (const std::string& tableName : db.tableNames()) {
        std::cout << "  " << tableName << '\n';
    }

    return 0;
}
