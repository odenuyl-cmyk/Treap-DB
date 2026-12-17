#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <filesystem>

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

struct IndexAggregate {
    using Sum = std::variant<std::monostate, std::int64_t, double>;

    std::size_t count = 0;
    Sum sum;
    std::optional<Value> minimum;
    std::optional<Value> maximum;

    // average is absent for empty ranges and text columns
    [[nodiscard]] std::optional<double> average() const {
        if (count == 0) {
            return std::nullopt;
        }
        if (const auto* integerSum = std::get_if<std::int64_t>(&sum)) {
            return static_cast<double>(*integerSum) / static_cast<double>(count);
        }
        if (const auto* realSum = std::get_if<double>(&sum)) {
            return *realSum / static_cast<double>(count);
        }
        return std::nullopt;
    }
};

class Table {
private:
    using Json = nlohmann::ordered_json;

    struct IndexBucket {
        Value indexedValue;
        std::vector<std::size_t> primaryKeys;
    };

    struct IndexAggregateAugmentation {
        using aggregate_type = IndexAggregate;

        static aggregate_type identity() {
            return {};
        }

        static aggregate_type combine(const aggregate_type& left, const IndexBucket& bucket, const aggregate_type& right) {
            aggregate_type middle;
            middle.count = bucket.primaryKeys.size();
            if (middle.count != 0) {
                middle.minimum = bucket.indexedValue;
                middle.maximum = bucket.indexedValue;
                middle.sum = sumForBucket(bucket);
            }

            aggregate_type result;
            result.count = left.count + middle.count + right.count;
            result.sum = addSums(addSums(left.sum, middle.sum), right.sum);
            result.minimum = chooseMinimum(chooseMinimum(left.minimum, middle.minimum), right.minimum);
            result.maximum = chooseMaximum(chooseMaximum(left.maximum, middle.maximum), right.maximum);
            return result;
        }

    private:
        static aggregate_type::Sum sumForBucket(const IndexBucket& bucket) {
            if (const auto* integerValue = std::get_if<int>(&bucket.indexedValue)) {
                const auto count = static_cast<std::uint64_t>(bucket.primaryKeys.size());
                const std::int64_t value = *integerValue;
                const auto magnitude = static_cast<std::uint64_t>(value < 0 ? -value : value);
                if (magnitude != 0) {
                    const std::uint64_t limit = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) +
                        (value < 0 ? 1u : 0u);
                    if (count > limit / magnitude) {
                        throw std::overflow_error("integer range sum exceeds int64_t");
                    }
                }
                const std::uint64_t product = magnitude * count;
                if (value < 0) {
                    if (product == static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) + 1u) {
                        return (std::numeric_limits<std::int64_t>::min)();
                    }
                    return -static_cast<std::int64_t>(product);
                }
                return static_cast<std::int64_t>(product);
            }
            if (const auto* realValue = std::get_if<double>(&bucket.indexedValue)) {
                return *realValue * static_cast<double>(bucket.primaryKeys.size());
            }
            return std::monostate{};
        }

        static aggregate_type::Sum addSums(const aggregate_type::Sum& left, const aggregate_type::Sum& right) {
            if (std::holds_alternative<std::monostate>(left)) {
                return right;
            }
            if (std::holds_alternative<std::monostate>(right)) {
                return left;
            }

            if (const auto* leftInteger = std::get_if<std::int64_t>(&left)) {
                const auto* rightInteger = std::get_if<std::int64_t>(&right);
                if (rightInteger == nullptr) {
                    throw std::logic_error("index aggregate mixed numeric types");
                }
                if ((*rightInteger > 0 && *leftInteger > (std::numeric_limits<std::int64_t>::max)() - *rightInteger) ||
                    (*rightInteger < 0 && *leftInteger < (std::numeric_limits<std::int64_t>::min)() - *rightInteger)) {
                    throw std::overflow_error("integer range sum exceeds int64_t");
                }
                return *leftInteger + *rightInteger;
            }

            const auto* leftReal = std::get_if<double>(&left);
            const auto* rightReal = std::get_if<double>(&right);
            if (leftReal == nullptr || rightReal == nullptr) {
                throw std::logic_error("index aggregate mixed numeric types");
            }
            return *leftReal + *rightReal;
        }

        static std::optional<Value> chooseMinimum(const std::optional<Value>& left, const std::optional<Value>& right) {
            if (!left) {
                return right;
            }
            if (!right) {
                return left;
            }
            return *right < *left ? right : left;
        }

        static std::optional<Value> chooseMaximum(const std::optional<Value>& left, const std::optional<Value>& right) {
            if (!left) {
                return right;
            }
            if (!right) {
                return left;
            }
            return *left < *right ? right : left;
        }
    };

    using IndexTreap = AugTreap<Value, IndexBucket, IndexAggregateAugmentation>;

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
        persistRow(primaryKey, *inserted, false);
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
        persistRow(primaryKey, *updated, false);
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
        persistRow(primaryKey, oldRow, true);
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
        persistIndexes();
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
        persistIndexes();
    }

    // returns primary keys whose indexed column exactly matches value.
    [[nodiscard]] std::vector<std::size_t> findByIndex(const std::string& columnName, const Value& value) const {
        const std::size_t column = schema_.columnIndex(columnName);
        validateIndexValue(column, value);
        const ColumnIndex* index = findIndex(column);
        if (index == nullptr) {
            throw std::invalid_argument("column has no index: " + columnName);
        }

        const IndexBucket* bucket = index->values->find(value);
        return bucket == nullptr ? std::vector<std::size_t>() : bucket->primaryKeys;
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
            [&result](const Value&, const IndexBucket& bucket) {
                result.insert(result.end(), bucket.primaryKeys.begin(), bucket.primaryKeys.end());
            });
        return result;
    }

    // returns count, sum, average, minimum, and maximum from one indexed range query
    // text columns have count/minimum/maximum; sum and average are unavailable
    [[nodiscard]] IndexAggregate aggregateByIndexRange(const std::string& columnName, const Value& low, const Value& high) const {
        const std::size_t column = schema_.columnIndex(columnName);
        validateIndexValue(column, low);
        validateIndexValue(column, high);
        const ColumnIndex* index = findIndex(column);
        if (index == nullptr) {
            throw std::invalid_argument("column has no index: " + columnName);
        }

        IndexAggregate result = index->values->rangeQuery(low, high);
        if (result.count == 0) {
            if (schema_.columns[column].type == ColumnType::Integer) {
                result.sum = std::int64_t{0};
            } else if (schema_.columns[column].type == ColumnType::Real) {
                result.sum = 0.0;
            }
        }
        return result;
    }

    // counts matching rows directly from the index augmentation without using primary keys.
    [[nodiscard]] std::size_t countByIndexRange(const std::string& columnName, const Value& low, const Value& high) const {
        return aggregateByIndexRange(columnName, low, high).count;
    }

    // visits rows with primary keys in [low, high], in ascending key order.
    template <typename Function>
    void forEachInRange(const std::size_t low, const std::size_t high, Function function) const {
        rows_.forEachInRange(low, high,
            [&function](const std::size_t& key, const Row& row) {
                function(key, row);
            });
    }

    void setStorage(const bool toggle, const std::filesystem::path& path) {
        storage_enabled = toggle;
        storage_path = path;
        if (!storage_enabled) return;

        const std::filesystem::path parent = storage_path.parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);

        if (!std::filesystem::exists(storage_path)) {
            writeStorageDocument(makeStorageDocument());
            return;
        }

        std::ifstream input(storage_path);
        if (!input) {
            throw std::runtime_error("could not open storage file: " + storage_path.string());
        }
        Json document;
        input >> document;
        if (!document.is_object() || !document.contains("rows") || !document["rows"].is_array()) {
            writeStorageDocument(makeStorageDocument());
        }
    }

private:
    static const char* columnTypeName(ColumnType type) {
        switch (type) {
            case ColumnType::Integer: return "integer";
            case ColumnType::Real: return "real";
            case ColumnType::Text: return "text";
        }
        throw std::runtime_error("invalid column type");
    }

    [[nodiscard]] Json makeStorageDocument() const {
        Json document = Json::object();
        document["version"] = 1;
        document["table_name"] = storage_path.stem().string();
        document["schema"] = Json::array();
        document["indexes"] = listIndexes();
        document["rows"] = Json::array();

        for (const Column& column : schema_.columns) {
            document["schema"].push_back({
                {"name", column.name},
                {"type", columnTypeName(column.type)}
            });
        }
        rows_.forEachInRange(0, (std::numeric_limits<std::size_t>::max)(),
            [&document](std::size_t primaryKey, const Row& row) {
                document["rows"].push_back(rowToJson(primaryKey, row));
            });
        return document;
    }

    static Json rowToJson(std::size_t primaryKey, const Row& row) {
        Json values = Json::array();
        for (const Value& cell : row.values) {
            std::visit([&values](const auto& value) {
                values.push_back(value);
            }, cell);
        }

        Json result = Json::object();
        result["primary_key"] = primaryKey;
        result["values"] = std::move(values);
        return result;
    }

    [[nodiscard]] Json readStorageDocument() const {
        std::ifstream input(storage_path);
        if (!input) {
            throw std::runtime_error("could not open storage file: " + storage_path.string());
        }

        Json document;
        input >> document;
        if (!document.is_object() || !document.contains("rows") || !document["rows"].is_array()) {
            throw std::runtime_error("storage file has no valid rows array: " + storage_path.string());
        }
        return document;
    }

    void writeStorageDocument(const Json& document) const {
        std::ofstream output(storage_path, std::ios::trunc);
        if (!output) {
            throw std::runtime_error("could not write storage file: " + storage_path.string());
        }
        output << std::setw(2) << document << '\n';
        if (!output) {
            throw std::runtime_error("could not finish writing storage file: " + storage_path.string());
        }
    }

    void persistRow(std::size_t primaryKey, const Row& row, bool eraseRow) const {
        if (!storage_enabled) return;

        Json document = readStorageDocument();
        Json& storedRows = document["rows"];
        const auto storedRow = std::find_if(storedRows.begin(), storedRows.end(),
            [primaryKey](const Json& candidate) {
                return candidate.is_object() && candidate.contains("primary_key") &&
                       candidate["primary_key"].is_number() &&
                       candidate["primary_key"].get<std::size_t>() == primaryKey;
            });

        if (eraseRow) {
            if (storedRow != storedRows.end()) storedRows.erase(storedRow);
        } else {
            Json serializedRow = rowToJson(primaryKey, row);
            if (storedRow == storedRows.end()) {
                storedRows.push_back(std::move(serializedRow));
            } else {
                *storedRow = std::move(serializedRow);
            }
        }

        writeStorageDocument(document);
    }

    void persistIndexes() const {
        if (!storage_enabled) return;
        Json document = readStorageDocument();
        document["indexes"] = listIndexes();
        writeStorageDocument(document);
    }

    static void addToIndex(IndexTreap& tree, const Value& value, std::size_t primaryKey) {
        const IndexBucket* existing = tree.find(value);
        if (existing == nullptr) {
            tree.insert(value, IndexBucket{value, std::vector<std::size_t>{primaryKey}});
            return;
        }

        std::vector<std::size_t> keys = existing->primaryKeys;
        const auto position = std::lower_bound(keys.begin(), keys.end(), primaryKey);
        if (position == keys.end() || *position != primaryKey) {
            keys.insert(position, primaryKey);
        }
        tree.insert(value, IndexBucket{value, std::move(keys)});
    }

    static void removeFromIndex(ColumnIndex& index, const Value& value, std::size_t primaryKey) {
        const IndexBucket* existing = index.values->find(value);
        if (existing == nullptr) {
            return;
        }

        std::vector<std::size_t> keys = existing->primaryKeys;
        const auto position = std::lower_bound(keys.begin(), keys.end(), primaryKey);
        if (position == keys.end() || *position != primaryKey) {
            return;
        }
        keys.erase(position);

        if (keys.empty()) {
            index.values->remove(value);
        } else {
            index.values->insert(value, IndexBucket{value, std::move(keys)});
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

    bool storage_enabled = false;
    std::filesystem::path storage_path;
};
