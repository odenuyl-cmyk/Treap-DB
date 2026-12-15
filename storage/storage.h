#pragma once

#include "../database/database.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <stdexcept>
#include <string>

inline const std::filesystem::path storage_path{"../stored_data"};
using json = nlohmann::ordered_json;

inline std::string columnTypeName(const ColumnType& type) {
    switch (type) {
        case ColumnType::Integer:
            return "integer";
        case ColumnType::Real:
            return "real";
        case ColumnType::Text:
            return "text";
    }

    throw std::runtime_error("invalid column type");
}

class Storage {
public:
    static void enableStorage(const std::string& name, const Database& db) {
        const std::filesystem::path databaseName{name};
        if (name.empty() || name == "." || name == ".." || databaseName.has_parent_path() || databaseName.has_root_name()) {
            throw std::invalid_argument("database name must be a file name");
        }

        std::error_code error;
        std::filesystem::create_directories(storage_path, error);
        if (error) {
            throw std::runtime_error("could not create storage directory: " + error.message());
        }

        std::filesystem::create_directories(storage_path/ (name), error);
        if (error) {
            throw std::runtime_error("could not create storage directory: " + error.message());
        }

        for (const auto& table : db.tableNames()) {
            const std::filesystem::path tableName{table};
            if (table.empty() || table == "." || table == ".." ||
                tableName.has_parent_path() || tableName.has_root_name()) {
                throw std::invalid_argument("table name must be a file name: " + table);
            }

            const std::filesystem::path filePath = storage_path / name / (table + ".json");
            const bool fileExists = std::filesystem::exists(filePath, error);
            if (error) {
                throw std::runtime_error("could not check table file '" + table + "': " + error.message());
            }
            if (fileExists) {
                if (!std::filesystem::is_regular_file(filePath, error) || error) {
                    throw std::runtime_error("table path exists but is not a regular file: " + filePath.string());
                }
                continue;
            }
            std::ofstream output(filePath);
            if (!output) {
                throw std::runtime_error("could not create table file: " + filePath.string());
            }

            json document = json::object();
            document["version"] = 1;
            document["table_name"] = table;
            document["schema"] = json::array();
            document["indexes"] = db.table(table).listIndexes();
            document["rows"] = json::array();

            for (const Column& column : db.table(table).schema().columns) {
                document["schema"].push_back({
                    {"name", column.name},
                    {"type", columnTypeName(column.type)} // map enum to "integer", "real", or "text"
                });
            }

            db.table(table).forEachInRange(0, (std::numeric_limits<std::size_t>::max)(),
                [&document](std::size_t primaryKey, const Row& row) {
                    json values = json::array();
                    for (const Value& cell : row.values) {
                        std::visit([&values](const auto& value) {
                            values.push_back(value);
                        }, cell);
                    }
                    document["rows"].push_back({
                        {"primary_key", primaryKey},
                        {"values", std::move(values)}
                    });
                });

            output << std::setw(2) << document << '\n';

            if (!output) {
                throw std::runtime_error("could not initialize table file: " + filePath.string());
            }
        }
    }
};
