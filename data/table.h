#pragma once

#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "../treaps/augtreap.h"

using Value = std::variant<int, double, std::string>;

struct Row {
    // positions within row must adhere to the columns defined within the schema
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
public:
    explicit Table(Schema schema) : schema_(std::move(schema)) {}

    [[nodiscard]] const Schema& schema() const {
        return schema_;
    }
    std::size_t size() {
        return rows_.size();
    }

    // inserts a primaryKey, row pair into the treap
    void insert(const std::size_t primaryKey, Row row) {
        schema_.validate(row);
        if (rows_.find(primaryKey) != nullptr) {
            throw std::invalid_argument("duplicate primary key");
        }
        rows_.insert(primaryKey, std::move(row));
    }

    const Row* find(const std::size_t primaryKey) {
        return rows_.find(primaryKey);
    }

    const Value* get(std::size_t primaryKey, const std::string& columnName) {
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
        if (rows_.find(primaryKey) == nullptr) return false;
        rows_.insert(primaryKey, std::move(row));
        return true;
    }

    bool erase(const std::size_t primaryKey) {
        if (rows_.find(primaryKey) == nullptr) return false;
        rows_.remove(primaryKey);
        return true;
    }

private:
    Schema schema_;
    AugTreap<std::size_t, Row> rows_;
};
