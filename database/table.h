#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "../treaps/augtreap.h"

using Value = std::variant<int, double, std::string>;

// positions within row must adhere to the columns defined within the schema
struct Row {
    std::vector<Value> values;
};

enum class ColumnType {
    Integer,
    Real,
    Text
};

struct Column {
    std::string name;
    ColumnType type;
};

// schema invariants: all columns are nonempty and unique
struct Schema {
    std::vector<Column> columns;

    // adds a column and enforces schema invariants
    void addColumn(const ColumnType type, const std::string& name) {
        if (name.empty()) {
            throw std::invalid_argument("name cannot be empty");
        }
        for (const Column& column : columns) {
            if (column.name == name) {
                throw std::invalid_argument("column with given name already exists");
            }
        }
        columns.push_back(Column{name, type});
    }

    // returns the index of a given column name within the schema
    [[nodiscard]] std::size_t columnIndex(const std::string& name) const {
        for (size_t i = 0; i < columns.size(); ++i) {
            if (columns[i].name == name) {
                return i;
            }
        }
        throw std::invalid_argument("column does not exist");
    }

    // ensures that a row type-checks with the schema at all columns
    void validate(const Row& row) const {
        if (row.values.size() != columns.size()) {
            throw std::invalid_argument("row size does not match columns size");
        }

        for (std::size_t i = 0; i < columns.size(); ++i) {
            const bool matches =
                (columns[i].type == ColumnType::Integer && std::holds_alternative<int>(row.values[i])) ||
                (columns[i].type == ColumnType::Real && std::holds_alternative<double>(row.values[i])) ||
                (columns[i].type == ColumnType::Text && std::holds_alternative<std::string>(row.values[i]));

            if (!matches) {
                throw std::invalid_argument("row types do not match schema");
            }
        }
    }
};

class Table {
private:
    using IndexTreap = AugTreap<Value, std::vector<std::size_t>>;

    struct ColumnIndex {
        std::size_t column;
        std::unique_ptr<IndexTreap> values;
    };

public:
    explicit Table(Schema schema) : schema_(std::move(schema)) {}

    [[nodiscard]] const Schema& schema() const {
        return schema_;
    }

    [[nodiscard]] std::vector<std::string> listIndexes() const {
        std::vector<std::string> names;
        names.reserve(indexes_.size());
        for (const ColumnIndex& index : indexes_) {
            names.push_back(schema_.columns[index.column].name);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    [[nodiscard]] std::size_t size() const {
        return rows_.size();
    }

    // inserts a primaryKey, row pair into the treap
    void insert(const std::size_t primaryKey, Row row) {
        schema_.validate(row);
        if (rows_.find(primaryKey) != nullptr) {
            throw std::invalid_argument("duplicate primary key");
        }
        rows_.insert(primaryKey, std::move(row));
        const Row* inserted = rows_.find(primaryKey);
        for (ColumnIndex& index : indexes_) {
            addToIndex(*index.values, inserted->values[index.column], primaryKey);
        }
    }

    [[nodiscard]] const Row* find(const std::size_t primaryKey) const {
        return rows_.find(primaryKey);
    }

    [[nodiscard]] const Value* get(std::size_t primaryKey, const std::string& columnName) const {
        const Row* row = find(primaryKey);
        if (row == nullptr) {
            return nullptr;
        }
        const size_t index = schema_.columnIndex(columnName);
        return &row->values[index];
    }

    // updates the row for a given key within the treap
    bool update(const std::size_t primaryKey, Row row) {
        schema_.validate(row);
        const Row* existing = rows_.find(primaryKey);
        if (existing == nullptr) {
            return false;
        }

        const Row oldRow = *existing;
        for (ColumnIndex& index : indexes_) {
            removeFromIndex(index, oldRow.values[index.column], primaryKey);
        }

        rows_.insert(primaryKey, std::move(row));
        const Row* updated = rows_.find(primaryKey);
        for (ColumnIndex& index : indexes_) {
            addToIndex(*index.values, updated->values[index.column], primaryKey);
        }
        return true;
    }

    bool erase(const std::size_t primaryKey) {
        const Row* existing = rows_.find(primaryKey);
        if (existing == nullptr) return false;
        const Row oldRow = *existing;
        for (ColumnIndex& index : indexes_) {
            removeFromIndex(index, oldRow.values[index.column], primaryKey);
        }
        rows_.remove(primaryKey);
        return true;
    }

    bool dropIndex(const std::string& columnName) {
        const std::size_t column = schema_.columnIndex(columnName);
        const auto index = std::find_if(indexes_.begin(), indexes_.end(),
            [column](const ColumnIndex& candidate) {
                return candidate.column == column;
            });
        if (index == indexes_.end()) return false;
        indexes_.erase(index);
        return true;
    }

    // builds a secondary index for a column - repeated values share a key bucket.
    void createIndex(const std::string& columnName) {
        const std::size_t column = schema_.columnIndex(columnName);
        if (findIndex(column) != nullptr) {
            throw std::invalid_argument("column is already indexed: " + columnName);
        }

        std::unique_ptr<IndexTreap> values(new IndexTreap());
        rows_.forEachInRange(0, (std::numeric_limits<std::size_t>::max)(),
            [&values, column](const std::size_t& key, const Row& row) {
                addToIndex(*values, row.values[column], key);
            });
        indexes_.push_back(ColumnIndex{column, std::move(values)});
    }

    // returns primary keys whose indexed column exactly matches value.
    [[nodiscard]] std::vector<std::size_t> findByIndex(const std::string& columnName, const Value& value) const {
        const std::size_t column = schema_.columnIndex(columnName);
        validateIndexValue(column, value);
        const ColumnIndex* index = findIndex(column);
        if (index == nullptr) {
            throw std::invalid_argument("column has no index: " + columnName);
        }

        const std::vector<std::size_t>* keys = index->values->find(value);
        return keys == nullptr ? std::vector<std::size_t>() : *keys;
    }

    // returns primary keys in indexed-value order, then primary-key order.
    [[nodiscard]] std::vector<std::size_t> findByIndexRange(const std::string& columnName, const Value& low, const Value& high) const {
        const std::size_t column = schema_.columnIndex(columnName);
        validateIndexValue(column, low);
        validateIndexValue(column, high);
        const ColumnIndex* index = findIndex(column);
        if (index == nullptr) {
            throw std::invalid_argument("column has no index: " + columnName);
        }

        std::vector<std::size_t> result;
        index->values->forEachInRange(low, high,
            [&result](const Value&, const std::vector<std::size_t>& keys) {
                result.insert(result.end(), keys.begin(), keys.end());
            });
        return result;
    }

    // visits rows with primary keys in [low, high], in ascending key order.
    template <typename Function>
    void forEachInRange(const std::size_t low, const std::size_t high, Function function) const {
        rows_.forEachInRange(low, high,
            [&function](const std::size_t& key, const Row& row) {
                function(key, row);
            });
    }

private:
    static void addToIndex(IndexTreap& tree, const Value& value, std::size_t primaryKey) {
        const std::vector<std::size_t>* existing = tree.find(value);
        if (existing == nullptr) {
            tree.insert(value, std::vector<std::size_t>{primaryKey});
            return;
        }

        std::vector<std::size_t> keys = *existing;
        const auto position = std::lower_bound(keys.begin(), keys.end(), primaryKey);
        if (position == keys.end() || *position != primaryKey) {
            keys.insert(position, primaryKey);
        }
        tree.insert(value, std::move(keys));
    }

    static void removeFromIndex(ColumnIndex& index, const Value& value, std::size_t primaryKey) {
        const std::vector<std::size_t>* existing = index.values->find(value);
        if (existing == nullptr) {
            return;
        }

        std::vector<std::size_t> keys = *existing;
        const auto position = std::lower_bound(keys.begin(), keys.end(), primaryKey);
        if (position == keys.end() || *position != primaryKey) {
            return;
        }
        keys.erase(position);

        if (keys.empty()) {
            index.values->remove(value);
        } else {
            index.values->insert(value, std::move(keys));
        }
    }

    void validateIndexValue(std::size_t column, const Value& value) const {
        const bool matches =
            (schema_.columns[column].type == ColumnType::Integer && std::holds_alternative<int>(value)) ||
            (schema_.columns[column].type == ColumnType::Real && std::holds_alternative<double>(value)) ||
            (schema_.columns[column].type == ColumnType::Text && std::holds_alternative<std::string>(value));
        if (!matches) {
            throw std::invalid_argument("query value type does not match indexed column");
        }
    }

    ColumnIndex* findIndex(std::size_t column) {
        for (ColumnIndex& index : indexes_) {
            if (index.column == column) return &index;
        }
        return nullptr;
    }

    [[nodiscard]] const ColumnIndex* findIndex(std::size_t column) const {
        for (const ColumnIndex& index : indexes_) {
            if (index.column == column) return &index;
        }
        return nullptr;
    }

    Schema schema_;
    AugTreap<std::size_t, Row> rows_;
    std::vector<ColumnIndex> indexes_;
};
