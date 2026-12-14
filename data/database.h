#pragma once

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "table.h"

class Database {
private:
    using ColumnPair = std::pair<std::string, ColumnType>;

    static Schema makeSchema(const std::vector<ColumnPair>& columns) {
        Schema schema;
        for (const auto& [name, type] : columns) {
            schema.addColumn(type, name);
        }
        return schema;
    }

public:
    void createTable(const std::string& tableName, const std::vector<ColumnPair>& columns,
                     const std::vector<std::string>& indexes = {}) {
        if (tableName.empty()) {
            throw std::invalid_argument("table name cannot be empty");
        }
        if (tables_.find(tableName) != tables_.end()) {
            throw std::invalid_argument("table name already exists: " + tableName);
        }

        auto newTable = std::make_unique<Table>(makeSchema(columns));
        for (const std::string& indexName : indexes) {
            newTable->createIndex(indexName);
        }
        tables_.emplace(tableName, std::move(newTable));
    }

    Table& table(const std::string& tableName) {
        const auto found = tables_.find(tableName);
        if (found == tables_.end()) {
            throw std::out_of_range("table does not exist: " + tableName);
        }
        return *found->second;
    }

    [[nodiscard]] const Table& table(const std::string& tableName) const {
        const auto found = tables_.find(tableName);
        if (found == tables_.end()) {
            throw std::out_of_range("table does not exist: " + tableName);
        }
        return *found->second;
    }

    [[nodiscard]] bool hasTable(const std::string& tableName) const {
        return tables_.find(tableName) != tables_.end();
    }

    bool dropTable(const std::string& tableName) {
        return tables_.erase(tableName) != 0;
    }

    void listTables() const {
        if (tables_.empty()) {
            std::cout << "no tables\n";
            return;
        }
        for (const auto& entry : tables_) {
            std::cout << entry.first << '\n';
        }
    }

private:
    std::unordered_map<std::string, std::unique_ptr<Table>> tables_;
};
