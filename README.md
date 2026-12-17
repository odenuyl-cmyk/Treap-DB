# TreapDB

TreapDB is my experimental database project built around randomized treaps. It includes reusable treap data structures as well as a small database layer with typed tables, secondary indexes, range queries, and JSON persistence.

---

## Why did I choose to use treaps?

I decided to use treaps as my underlying data structure due to their desirable height properties, notably having height in O(log n) with high probability. Treaps allow for an almost guaranteed balance while having significantly lighter-weight implementations than their deterministic self-balancing counterparts.

Additionally, augmenting the treaps allows for very efficient aggregate queries and does calculations and reductions automatically upon insert or update, which works very naturally for databases.

---

## What can it do?



### Treap data structures

- Store key/value pairs with insert, lookup, update, and removal operations.
- Track subtree sizes and retrieve the key at a given rank.
- Visit key/value pairs in an inclusive key range.
- Support custom subtree augmentations through an augmentation policy. `AugTreap` exposes whole-tree, prefix, suffix, and range aggregate queries.

Treap operations have expected logarithmic time complexity when priorities are randomized. Range traversal also incurs an additional cost based on how many entries fall in the requested range.

### Database layer

- Define tables with `int`, `double`, and `std::string` columns; rows are checked against the schema.
- Store rows by primary key in a treap and create secondary indexes on selected columns.
- Search indexed columns for exact values or value ranges. Duplicate index values share a bucket of primary keys.
- Aggregate an indexed value range without collecting the matching primary keys: count, sum, average, minimum, and maximum. Text indexes support count and extrema; numeric indexes support all five.
- Insert, find, update, and erase rows; create or drop indexes; create, inspect, and drop tables.
- List table or index names in sorted order.

### JSON persistence

- Save each table's schema, index definitions, and rows as JSON.
- Load a database from its table files and rebuild its in-memory tables and indexes.
- Continue persisting row changes after a database has been loaded.

---

## Example

```cpp
#include "database/database.h"

#include <string>

int main() {
    Database db;
    db.createTable("People", {
        {"name", ColumnType::Text},
        {"age", ColumnType::Integer}
    }, {"age"});

    Table& people = db.table("People");
    people.insert(1, Row{{std::string("Maya Chen"), 29}});

    for (std::size_t key : people.findByIndexRange("age", 25, 35)) {
        const Row* row = people.find(key);
        // Read the matching row's values.
    }

    const IndexAggregate result = people.aggregateByIndexRange("age", 25, 35);
    const auto count = result.count;
    const auto sum = std::get<std::int64_t>(result.sum);
    const auto average = result.average();
    const auto minimum = std::get<int>(*result.minimum);
    const auto maximum = std::get<int>(*result.maximum);
}
```

To persist tables, include `storage/storage.h` and call `Storage::enableStorage("Demo", db)`. Tables created afterward are stored under `../stored_data/Demo`. To reopen them, use `Database db = Storage::loadDatabase("Demo");`.

---

## Build and tests

Requires CMake 4.1 or newer and a C++17 compiler. CMake fetches nlohmann/json if it is not already available.

```sh
cmake -S . -B build
cmake --build build
```

The project has standalone test executables for the base treap, augmented treap, table, database, and persistence layers. For example, the storage test can be built with `cmake --build build --target storage_test`, and it can be run using the generated executable in the build directory.

---

## Current limitations

Persistence is at the moment in an experimental phase. Each row insert, update, or deletion currently rewrites the table's full JSON document, so write cost grows with table size. The treaps and indexes are rebuilt in memory when loading.
