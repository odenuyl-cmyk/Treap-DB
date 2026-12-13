#include <ctime>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <variant>

#include "../data/table.h"

using Reference = std::map<std::size_t, Row>;

bool rowsEqual(const Row& left, const Row& right) {
    return left.values == right.values;
}

void printRow(std::size_t primaryKey, const Row& row) {
    std::cout << "  key=" << primaryKey << " values=[";
    for (std::size_t i = 0; i < row.values.size(); ++i) {
        if (i != 0) std::cout << ", ";
        std::visit([](const auto& value) { std::cout << value; }, row.values[i]);
    }
    std::cout << "]\n";
}

Row makeRow(int number) {
    return Row{{
        std::string("person_") + std::to_string(number),
        number,
        number * 0.5
    }};
}

Schema makeSchema() {
    Schema schema;
    schema.addColumn(ColumnType::Text, "name");
    schema.addColumn(ColumnType::Integer, "age");
    schema.addColumn(ColumnType::Real, "score");
    return schema;
}

bool checkSchema() {
    Schema schema = makeSchema();

    if (schema.columnIndex("name") != 0 ||
        schema.columnIndex("age") != 1 ||
        schema.columnIndex("score") != 2) {
        std::cerr << "FAIL: columnIndex returned an incorrect position\n";
        return false;
    }

    try {
        schema.columnIndex("missing");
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

bool verify(Table& table, const Reference& reference, int step) {
    if (table.size() != reference.size()) {
        std::cerr << "FAIL at step " << step
                  << ": size mismatch (table=" << table.size()
                  << ", map=" << reference.size() << ")\n";
        return false;
    }

    for (Reference::const_iterator it = reference.begin(); it != reference.end(); ++it) {
        const Row* actual = table.find(it->first);
        if (actual == nullptr || !rowsEqual(*actual, it->second)) {
            std::cerr << "FAIL at step " << step
                      << ": incorrect or missing row for key " << it->first << "\n";
            return false;
        }
    }

    return true;
}

int main() {
    if (!checkSchema()) return 1;

    Table table(makeSchema());
    Reference reference;

    const unsigned int seed = static_cast<unsigned int>(std::time(nullptr));
    std::cout << "Seed: " << seed << "\n";
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<std::size_t> keyDist(0, 500);
    std::uniform_int_distribution<int> valueDist(0, 100);
    std::uniform_int_distribution<int> operationDist(0, 99);

    const int NUM_OPERATIONS = 100000;
    const int VERIFY_EVERY = 100;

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
    }

    if (!verify(table, reference, NUM_OPERATIONS)) return 1;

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
    return 0;
}
