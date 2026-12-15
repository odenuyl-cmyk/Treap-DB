#pragma once

#include <algorithm>
#include <filesystem>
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
    // database-level table management functions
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
        if (storage_enabled_) {
            newTable->setStorage(true, storage_directory_ / (tableName + ".json"));
        }
        tables_.emplace(tableName, std::move(newTable));
    }

    // Enable persistence for current tables and remember the directory so tables
    // created later are attached to storage as well.
    void setStorageDirectory(const std::filesystem::path& directory) {
        storage_directory_ = directory;
        storage_enabled_ = true;
        for (auto& [tableName, table] : tables_) {
            table->setStorage(true, storage_directory_ / (tableName + ".json"));
        }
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

    [[nodiscard]] std::vector<std::string> tableNames() const {
        std::vector<std::string> names;
        names.reserve(tables_.size());
        for (const auto& entry : tables_) {
            names.push_back(entry.first);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

private:
    std::unordered_map<std::string, std::unique_ptr<Table>> tables_;
    bool storage_enabled_ = false;
    std::filesystem::path storage_directory_;
};
