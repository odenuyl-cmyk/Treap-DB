#include <ctime>
#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "../database/table.h"

using Reference = std::map<std::size_t, Row>;

bool rowsEqual(const Row& left, const Row& right) {
    return left.values == right.values;
}

// prints a row of data in a readable format, displaying key name and row values
void printRow(std::size_t primaryKey, const Row& row) {
    std::cout << "  key=" << primaryKey << " values=[";
    for (std::size_t i = 0; i < row.values.size(); ++i) {
        if (i != 0) std::cout << ", ";
        std::visit([](const auto& value) { std::cout << value; }, row.values[i]);
    }
    std::cout << "]\n";
}

// makes simple rows for the stress test
Row makeRow(int number) {
    return Row{{
        std::string("person_") + std::to_string(number),
        number,
        number * 0.5
    }};
}

// creates name, age, score schema
Schema makeSchema() {
    Schema schema;
    schema.addColumn(ColumnType::Text, "name");
    schema.addColumn(ColumnType::Integer, "age");
    schema.addColumn(ColumnType::Real, "score");
    return schema;
}

// looks up and prints the resulting rows in the main treap from a given query
void printQueryResults(Table& table, const std::string& title, const std::vector<std::size_t>& keys) {
    std::cout << title << " (" << keys.size() << " rows):\n";
    for (std::size_t key : keys) {
        const Row* row = table.find(key);
        if (row != nullptr) printRow(key, *row);
    }
}

// set list of realistic people, indexed by all columns and performs various queries
void runQueryDemo() {
    struct PersonSeed {
        std::size_t id;
        const char* name;
        int age;
        double score;
    };

    const PersonSeed people[] = {
        {1001, "Maya Chen", 29, 91.4},
        {1002, "Noah Williams", 34, 84.7},
        {1003, "Sofia Patel", 41, 96.2},
        {1004, "Ethan Brooks", 26, 78.9},
        {1005, "Amara Johnson", 37, 89.5},
        {1006, "Liam Garcia", 32, 93.1},
        {1007, "Zoe Kim", 45, 87.6},
        {1008, "Caleb Thompson", 30, 90.0},
        {1009, "Isabella Rivera", 28, 95.3},
        {1010, "Lucas Martin", 39, 81.8},
        {1011, "Ava Robinson", 34, 92.7},
        {1012, "Mateo Clark", 52, 88.4},
        {1013, "Nina Shah", 31, 97.0},
        {1014, "Owen Lee", 43, 83.2},
        {1015, "Layla Davis", 27, 90.8},
        {1016, "Elijah Wilson", 36, 86.1},
        {1017, "Grace Nguyen", 40, 94.6},
        {1018, "Julian Perez", 33, 79.5},
        {1019, "Chloe Anderson", 38, 91.9},
        {1020, "Samuel Wright", 25, 88.8},
        {1021, "Mia Thompson", 34, 85.9},
        {1022, "Daniel Kim", 47, 98.1},
        {1023, "Priya Desai", 29, 93.8},
        {1024, "Henry Adams", 35, 90.4}
    };

    Table peopleTable(makeSchema());
    for (const PersonSeed& person : people) {
        peopleTable.insert(person.id, Row{{
            std::string(person.name), person.age, person.score
        }});
    }

    peopleTable.createIndex("name");
    peopleTable.createIndex("age");
    peopleTable.createIndex("score");

    std::cout << "\nREALISTIC DATASET QUERY DEMO\n";
    std::cout << "Loaded " << peopleTable.size()
              << " people and created name, age, and score indexes.\n";

    printQueryResults(peopleTable, "Exact name lookup: Maya Chen",
        peopleTable.findByIndex("name", std::string("Maya Chen")));
    printQueryResults(peopleTable, "Age range: 30 through 39",
        peopleTable.findByIndexRange("age", 30, 39));
    printQueryResults(peopleTable, "Score range: 90.0 through 100.0",
        peopleTable.findByIndexRange("score", 90.0, 100.0));

    std::cout << "Primary-key range: 1005 through 1010:\n";
    peopleTable.forEachInRange(1005, 1010,
        [](std::size_t key, const Row& row) { printRow(key, row); });
}

// verifies all of our schema invariants hold
bool checkSchema() {
    Schema schema = makeSchema();

    if (schema.columnIndex("name") != 0 ||
        schema.columnIndex("age") != 1 ||
        schema.columnIndex("score") != 2) {
        std::cerr << "FAIL: columnIndex returned an incorrect position\n";
        return false;
    }

    try {
        (void)schema.columnIndex("missing");
        std::cerr << "FAIL: columnIndex did not reject an unknown column\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected
    }

    try {
        schema.addColumn(ColumnType::Integer, "age");
        std::cerr << "FAIL: addColumn allowed a duplicate column name\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected
    }

    try {
        schema.addColumn(ColumnType::Integer, "");
        std::cerr << "FAIL: addColumn allowed an empty column name\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected
    }

    schema.validate(makeRow(10));

    try {
        schema.validate(Row{{std::string("too few"), 1}});
        std::cerr << "FAIL: validate accepted a row with the wrong number of values\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected
    }

    try {
        schema.validate(Row{{std::string("wrong type"), std::string("not an int"), 1.0}});
        std::cerr << "FAIL: validate accepted a value with the wrong type\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected
    }

    return true;
}

// checks stored table values against a reference map
bool verify(Table& table, const Reference& reference, int step) {
    if (table.size() != reference.size()) {
        std::cerr << "FAIL at step " << step
                  << ": size mismatch (table=" << table.size()
                  << ", map=" << reference.size() << ")\n";
        return false;
    }

    for (auto it = reference.begin(); it != reference.end(); ++it) {
        const Row* actual = table.find(it->first);
        if (actual == nullptr || !rowsEqual(*actual, it->second)) {
            std::cerr << "FAIL at step " << step
                      << ": incorrect or missing row for key " << it->first << "\n";
            return false;
        }
    }

    return true;
}

// ensures indexes are correct based on a reference map
bool verifyIndexes(const Table& table, const Reference& reference, int step) {
    std::vector<std::size_t> expectedExact;
    std::vector<std::pair<int, std::size_t>> expectedRangePairs;
    std::vector<std::size_t> expectedName;

    for (auto it = reference.begin(); it != reference.end(); ++it) {
        const int age = std::get<int>(it->second.values[1]);
        if (age == 50) expectedExact.push_back(it->first);
        if (age >= 20 && age <= 60) {
            expectedRangePairs.emplace_back(age, it->first);
        }
        if (std::get<std::string>(it->second.values[0]) == "person_50") {
            expectedName.push_back(it->first);
        }
    }

    std::sort(expectedRangePairs.begin(), expectedRangePairs.end());
    std::vector<std::size_t> expectedRange;
    for (const auto& entry : expectedRangePairs) {
        expectedRange.push_back(entry.second);
    }

    const std::vector<std::size_t> actualExact = table.findByIndex("age", 50);
    if (actualExact != expectedExact) {
        std::cerr << "FAIL at step " << step << ": exact age index lookup mismatch\n";
        return false;
    }

    const std::vector<std::size_t> actualRange =
        table.findByIndexRange("age", 20, 60);
    if (actualRange != expectedRange) {
        std::cerr << "FAIL at step " << step << ": age index range lookup mismatch\n";
        return false;
    }

    const std::vector<std::size_t> actualName =
        table.findByIndex("name", std::string("person_50"));
    if (actualName != expectedName) {
        std::cerr << "FAIL at step " << step << ": duplicate text index lookup mismatch\n";
        return false;
    }

    return true;
}

int main() {
    if (!checkSchema()) {
        return 1;
    }

    Table table(makeSchema());
    Reference reference;

    // build indexes after inserting rows to check that createIndex indexes existing data
    for (std::size_t key = 0; key < 40; ++key) {
        Row row = makeRow(static_cast<int>((key % 5) * 10));
        table.insert(key, row);
        reference[key] = row;
    }
    table.createIndex("age");
    table.createIndex("name");
    table.createIndex("score");

    if (!verifyIndexes(table, reference, 0)) {
        return 1;
    }

    try {
        table.createIndex("age");
        std::cerr << "FAIL: createIndex allowed a duplicate index\n";
        return 1;
    } catch (const std::invalid_argument&) {
        // expected
    }

    try {
        (void)table.findByIndex("age", std::string("wrong type"));
        std::cerr << "FAIL: index lookup accepted a value of the wrong type\n";
        return 1;
    } catch (const std::invalid_argument&) {
        // expected
    }

    const auto seed = static_cast<unsigned int>(std::time(nullptr));
    std::cout << "Seed: " << seed << "\n";
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<std::size_t> keyDist(0, 500);
    std::uniform_int_distribution<int> valueDist(0, 100);
    std::uniform_int_distribution<int> operationDist(0, 99);

    constexpr int NUM_OPERATIONS = 100000;
    constexpr int VERIFY_EVERY = 100;

    for (int step = 1; step <= NUM_OPERATIONS; ++step) {
        const std::size_t key = keyDist(rng);
        const int operation = operationDist(rng);

        if (operation < 35) {
            Row row = makeRow(valueDist(rng));
            if (reference.find(key) == reference.end()) {
                table.insert(key, row);
                reference[key] = row;
            } else {
                try {
                    table.insert(key, row);
                    std::cerr << "FAIL at step " << step
                              << ": insert accepted duplicate key " << key << "\n";
                    return 1;
                } catch (const std::invalid_argument&) {
                    // expected
                }
            }
        } else if (operation < 60) {
            Row row = makeRow(valueDist(rng));
            const bool expectedUpdated = reference.find(key) != reference.end();
            const bool actualUpdated = table.update(key, row);
            if (actualUpdated != expectedUpdated) {
                std::cerr << "FAIL at step " << step
                          << ": update returned the wrong result for key " << key << "\n";
                return 1;
            }
            if (expectedUpdated) reference[key] = row;
        } else if (operation < 80) {
            const bool expectedErased = reference.erase(key) != 0;
            const bool actualErased = table.erase(key);
            if (actualErased != expectedErased) {
                std::cerr << "FAIL at step " << step
                          << ": erase returned the wrong result for key " << key << "\n";
                return 1;
            }
        } else {
            const Row* actual = table.find(key);
            Reference::const_iterator expected = reference.find(key);
            if (expected == reference.end()) {
                if (actual != nullptr) {
                    std::cerr << "FAIL at step " << step
                              << ": find(" << key << ") should return nullptr\n";
                    return 1;
                }
            } else if (actual == nullptr || !rowsEqual(*actual, expected->second)) {
                std::cerr << "FAIL at step " << step
                          << ": find returned an incorrect row for key " << key << "\n";
                return 1;
            }
        }

        if (step % VERIFY_EVERY == 0 && !verify(table, reference, step)) {
            return 1;
        }
        if (step % VERIFY_EVERY == 0 && !verifyIndexes(table, reference, step)) {
            return 1;
        }
    }

    if (!verify(table, reference, NUM_OPERATIONS)) return 1;
    if (!verifyIndexes(table, reference, NUM_OPERATIONS)) return 1;

    std::cout << "ALL TESTS PASSED\n";
    std::cout << "Operations performed: " << NUM_OPERATIONS << "\n";
    std::cout << "Final number of rows: " << table.size() << "\n";
    std::cout << "Reference container: std::map<std::size_t, Row>\n";
    std::cout << "Sample records (up to 10):\n";
    std::size_t printed = 0;
    for (Reference::const_iterator it = reference.begin();
         it != reference.end() && printed < 10; ++it, ++printed) {
        printRow(it->first, it->second);
        const Value* age = table.get(it->first, "age");
        const int ageInt = std::get<int>(*age);
        std::cout << "age: " << ageInt << '\n';
    }
    const std::size_t ageIndex = table.schema().columnIndex("age");

    table.forEachInRange(10, 20, [ageIndex](std::size_t key, const Row& row) {
        std::cout << "key: " << key
                  << " age: " << std::get<int>(row.values[ageIndex])
                  << '\n';
    });
    runQueryDemo();
    return 0;
}