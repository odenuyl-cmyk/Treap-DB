#pragma once

#include "table.h"

class Database {
private:
    static Schema makeSchema(const std::vector<std::pair<std::string, ColumnType>>& columns) {
        Schema schema;

        for (const auto& [name, type] : columns) {
            schema.addColumn(type, name);
        }

        return schema;
    }


public:
    Database();
    ~Database();

    Table createTable(const std::string& tableName, const std::vector<std::pair<std::string, ColumnType>>& columns,
                        const std::vector<std::string>& indexes) {
        auto table = Table(makeSchema(columns));
        
        for (const auto& index : indexes) {
            table.createIndex(index);
        }


    }


};