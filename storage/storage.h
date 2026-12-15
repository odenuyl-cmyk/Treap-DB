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
    static void enableStorage(const std::string& name, Database& db) {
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
        db.setStorageDirectory(storage_path / name);
    }

    static Database loadDatabase(const std::string& name) {
        const std::filesystem::path databaseName{name};
        if (name.empty() || name == "." || name == ".." ||
            databaseName.has_parent_path() || databaseName.has_root_name()) {
            throw std::invalid_argument("database name must be a folder name");
        }

        const std::filesystem::path root = storage_path / name;
        std::error_code error;
        if (!std::filesystem::exists(root, error) || error ||
            !std::filesystem::is_directory(root, error) || error) {
            throw std::runtime_error("could not load database directory: " + root.string());
        }

        Database db;
        std::filesystem::directory_iterator file(root, error);
        const std::filesystem::directory_iterator end;
        if (error) {
            throw std::runtime_error("could not read database directory: " + error.message());
        }

        for (; file != end; file.increment(error)) {
            if (error) {
                throw std::runtime_error("could not read database directory: " + error.message());
            }
            if (!file->is_regular_file(error)) {
                if (error) {
                    throw std::runtime_error("could not inspect database entry: " + error.message());
                }
                continue;
            }

            const std::filesystem::path filePath = file->path();
            if (filePath.extension() != ".json") {
                continue;
            }

            std::ifstream input(filePath);
            if (!input) {
                throw std::runtime_error("could not open table file: " + filePath.string());
            }
            json document;
            input >> document;
            if (!document.is_object() || !document.contains("table_name") ||
                !document["table_name"].is_string() || !document.contains("schema") ||
                !document["schema"].is_array() || !document.contains("indexes") ||
                !document["indexes"].is_array() || !document.contains("rows") ||
                !document["rows"].is_array()) {
                throw std::runtime_error("invalid table file metadata: " + filePath.string());
            }

            const std::string tableName = document["table_name"].get<std::string>();
            const std::filesystem::path safeTableName{tableName};
            if (tableName.empty() || tableName == "." || tableName == ".." ||
                safeTableName.has_parent_path() || safeTableName.has_root_name()) {
                throw std::runtime_error("invalid table name in: " + filePath.string());
            }

            std::vector<std::pair<std::string, ColumnType>> columns;
            for (const json& column : document["schema"]) {
                if (!column.is_object() || !column.contains("name") || !column["name"].is_string() ||
                    !column.contains("type") || !column["type"].is_string()) {
                    throw std::runtime_error("invalid schema entry in: " + filePath.string());
                }
                const std::string type = column["type"].get<std::string>();
                ColumnType columnType;
                if (type == "integer") columnType = ColumnType::Integer;
                else if (type == "real") columnType = ColumnType::Real;
                else if (type == "text") columnType = ColumnType::Text;
                else throw std::runtime_error("unknown column type '" + type + "' in " + filePath.string());
                columns.emplace_back(column["name"].get<std::string>(), columnType);
            }

            std::vector<std::string> indexes;
            for (const json& index : document["indexes"]) {
                if (!index.is_string()) throw std::runtime_error("invalid index entry in: " + filePath.string());
                indexes.push_back(index.get<std::string>());
            }

            db.createTable(tableName, columns, indexes);
            Table& table = db.table(tableName);
            for (const json& storedRow : document["rows"]) {
                if (!storedRow.is_object() || !storedRow.contains("primary_key") ||
                    !storedRow.contains("values") || !storedRow["values"].is_array() ||
                    storedRow["values"].size() != columns.size()) {
                    throw std::runtime_error("invalid row entry in: " + filePath.string());
                }

                const json& key = storedRow["primary_key"];
                if (!key.is_number_unsigned() && (!key.is_number_integer() || key.get<long long>() < 0)) {
                    throw std::runtime_error("invalid primary key in: " + filePath.string());
                }
                Row row;
                row.values.reserve(columns.size());
                for (std::size_t i = 0; i < columns.size(); ++i) {
                    const json& value = storedRow["values"][i];
                    switch (columns[i].second) {
                        case ColumnType::Integer:
                            if (!value.is_number_integer()) throw std::runtime_error("row value type mismatch in " + filePath.string());
                            row.values.emplace_back(value.get<int>());
                            break;
                        case ColumnType::Real:
                            if (!value.is_number()) throw std::runtime_error("row value type mismatch in " + filePath.string());
                            row.values.emplace_back(value.get<double>());
                            break;
                        case ColumnType::Text:
                            if (!value.is_string()) throw std::runtime_error("row value type mismatch in " + filePath.string());
                            row.values.emplace_back(value.get<std::string>());
                            break;
                    }
                }
                table.insert(key.get<std::size_t>(), std::move(row));
            }
        }

        db.setStorageDirectory(root);
        return db;
    }
};
