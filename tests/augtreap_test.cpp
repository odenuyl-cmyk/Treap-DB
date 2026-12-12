#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <stdexcept>
#include <ctime>
#include <climits>
#include <cstdint>

#include "../treaps/augtreap.h"

struct Stats {
    long long count;
    long long sum;
    long long min;
    long long max;
    uint64_t hash;
    uint64_t power;

    bool operator==(const Stats& other) const {
        return count == other.count && sum == other.sum && min == other.min &&
               max == other.max && hash == other.hash && power == other.power;
    }
    bool operator!=(const Stats& other) const { return !(*this == other); }
};

std::ostream& operator<<(std::ostream& os, const Stats& s) {
    return os << "{count=" << s.count << ", sum=" << s.sum << ", min=" << s.min
              << ", max=" << s.max << ", hash=" << s.hash << "}";
}

struct StatsAugmentation {
    using aggregate_type = Stats;
    static constexpr uint64_t BASE = 1000003;

    static aggregate_type identity() {
        return {0, 0, LLONG_MAX, LLONG_MIN, 0, 1};
    }

    static aggregate_type combine(const aggregate_type& left, const long long& value, const aggregate_type& right) {
        Stats result;
        result.count = left.count + 1 + right.count;
        result.sum = left.sum + value + right.sum;
        result.min = std::min({left.min, value, right.min});
        result.max = std::max({left.max, value, right.max});
        result.hash = (left.hash * BASE + static_cast<uint64_t>(value)) * right.power + right.hash;
        result.power = left.power * BASE * right.power;
        return result;
    }
};

using TestTreap = AugTreap<int, long long, StatsAugmentation>;
using Reference = std::map<int, long long>;

Stats expectedRange(const Reference& reference, int low, int high) {
    Stats result = StatsAugmentation::identity();
    for (auto it = reference.lower_bound(low); it != reference.end() && it->first <= high; ++it) {
        result = StatsAugmentation::combine(result, it->second, StatsAugmentation::identity());
    }
    return result;
}

bool checkQuery(const char* name, int low, int high, const Stats& actual, const Stats& expected, int step) {
    if (actual != expected) {
        std::cerr << "FAIL at step " << step << ": " << name << "(" << low << ", " << high << ")\n"
                  << "  got      " << actual << "\n"
                  << "  expected " << expected << "\n";
        return false;
    }
    return true;
}

bool verify(TestTreap& treap, const Reference& reference, int step, std::mt19937_64& rng) {
    if (treap.size() != reference.size()) {
        std::cerr << "FAIL at step " << step
                  << ": size mismatch (treap=" << treap.size()
                  << ", map=" << reference.size() << ")\n";
        return false;
    }

    std::size_t rank = 0;
    for (auto it = reference.begin(); it != reference.end(); ++it) {
        const long long* actualValue = treap.find(it->first);
        if (actualValue == nullptr || *actualValue != it->second) {
            std::cerr << "FAIL at step " << step
                      << ": incorrect or missing value for key " << it->first << "\n";
            return false;
        }
        if (treap.rank(rank) != it->first) {
            std::cerr << "FAIL at step " << step
                      << ": rank(" << rank << ") returned " << treap.rank(rank)
                      << ", expected " << it->first << "\n";
            return false;
        }
        ++rank;
    }

    if (!checkQuery("aggregate", INT_MIN, INT_MAX, treap.aggregate(),
                    expectedRange(reference, INT_MIN, INT_MAX), step)) {
        return false;
    }

    std::uniform_int_distribution<int> queryDist(-1100, 1100);
    for (int q = 0; q < 20; ++q) {
        int low = queryDist(rng);
        int high = queryDist(rng);
        if (high < low) std::swap(low, high);

        if (q == 0) { low = INT_MIN; high = INT_MAX; }
        if (q == 1) { high = low; }
        if (q == 2 && !reference.empty()) { low = high = reference.begin()->first; }
        if (q == 3 && !reference.empty()) { low = high = reference.rbegin()->first; }
        if (q == 4) { low = 2000; high = 3000; }
        if (q == 5) { low = -3000; high = -2000; }

        if (!checkQuery("rangeQuery", low, high, treap.rangeQuery(low, high),
                        expectedRange(reference, low, high), step)) {
            return false;
        }
        if (!checkQuery("prefixQuery", INT_MIN, high, treap.prefixQuery(high),
                        expectedRange(reference, INT_MIN, high), step)) {
            return false;
        }
        if (!checkQuery("suffixQuery", low, INT_MAX, treap.suffixQuery(low),
                        expectedRange(reference, low, INT_MAX), step)) {
            return false;
        }
    }

    try {
        treap.rangeQuery(10, 5);
        std::cerr << "FAIL at step " << step << ": rangeQuery(10, 5) did not throw\n";
        return false;
    } catch (const std::invalid_argument&) {
        // expected exception
    } catch (const std::exception& e) {
        std::cerr << "FAIL at step " << step
                  << ": rangeQuery(10, 5) threw the wrong exception: " << e.what() << "\n";
        return false;
    }

    return true;
}

int main() {
    TestTreap treap;
    Reference reference;

    unsigned int seed = static_cast<unsigned int>(std::time(nullptr));
    std::cout << "Seed: " << seed << std::endl;

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> keyDist(-1000, 1000);
    std::uniform_int_distribution<long long> valueDist(-1000000, 1000000);
    std::uniform_int_distribution<int> operationDist(0, 99);

    if (!verify(treap, reference, 0, rng)) {
        return 1;
    }

    const int NUM_OPERATIONS = 100000;
    const int VERIFY_EVERY = 100;

    for (int step = 1; step <= NUM_OPERATIONS; ++step) {
        int key = keyDist(rng);
        int operation = operationDist(rng);

        if (operation < 65) {
            long long value = valueDist(rng);
            treap.insert(key, value);
            reference[key] = value;
        } else if (operation < 75) {
            treap.remove(key);
            reference.erase(key);
        } else {
            int low = keyDist(rng);
            int high = keyDist(rng);
            if (high < low) std::swap(low, high);

            if (!checkQuery("rangeQuery", low, high, treap.rangeQuery(low, high),
                            expectedRange(reference, low, high), step)) {
                return 1;
            }
        }

        if (step % VERIFY_EVERY == 0) {
            if (!verify(treap, reference, step, rng)) {
                return 1;
            }
        }

        if (step % 10000 == 0) {
            std::cout << "  " << step << " / " << NUM_OPERATIONS << " operations ok" << std::endl;
        }
    }

    while (!reference.empty()) {
        int key = reference.begin()->first;
        treap.remove(key);
        reference.erase(key);
    }
    if (!verify(treap, reference, NUM_OPERATIONS + 1, rng)) {
        return 1;
    }

    std::cout << "ALL TESTS PASSED\n";
    std::cout << "Operations performed: " << NUM_OPERATIONS << "\n";
    std::cout << "Reference container: std::map<int, long long>\n";

    return 0;
}