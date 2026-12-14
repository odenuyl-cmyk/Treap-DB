#pragma once

#include "../database/database.h"

#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string>

inline const std::filesystem::path storage_path{"../stored_data"};

class Storage {
public:
    static void enableStorage(const std::string& name, const Database& db) {
        (void)db; // Database contents will be used when serialization is added.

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
            output << "{}\n";
            if (!output) {
                throw std::runtime_error("could not initialize table file: " + filePath.string());
            }
        }
    }
};
