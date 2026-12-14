#pragma once

#include <cstdint>
#include <stdexcept>
#include <random>
#include <functional>

struct NoAugmentation {
    using aggregate_type = char;

    static aggregate_type identity() {
        return 0;
    }

    template <typename V>
    static aggregate_type combine(aggregate_type left, const V& value, aggregate_type right) {
        return 0;
    }
};

template <typename K, typename V, typename Aug = NoAugmentation>
class Treap {
    protected:
        struct Node {
            K key;
            V value;
            uint64_t priority;
            Node* left;
            Node* right;
            size_t size;

            typename Aug::aggregate_type aggregate;
        }; 

        Node* root = nullptr;

        // updates the size value of a given node
        static void update(Node* node) {
            if (node == nullptr) return;

            size_t leftSize = node->left ? node->left->size : 0;
            size_t rightSize = node->right ? node->right->size : 0;

            node->size = 1 + leftSize + rightSize;

            auto leftAgg = node->left ? node->left->aggregate : Aug::identity();
            auto rightAgg = node->right ? node->right->aggregate : Aug::identity();

            node->aggregate = Aug::combine(leftAgg, node->value, rightAgg);
        }

        // inserts a new node in the correct place in an existing tree
        Node* insert(Node* node, Node* newNode) {
            if (node == nullptr) {
                return newNode;
            }

            if (newNode->priority > node->priority) {
                split(node, newNode->key, newNode->left, newNode->right);
                update(newNode);
                return newNode;
            }

            if (newNode->key < node->key) {
                node->left = insert(node->left, newNode);
            } else if (newNode->key > node->key) {
                node->right = insert(node->right, newNode);
            }

            update(node);
            return node;
        }

        // removes a key-value pair from a tree
        Node* remove(Node* node, K key) {
            if (node == nullptr) return nullptr;

            if (key < node->key) {
                node->left = remove(node->left, key);
            } else if (key > node->key) {
                node->right = remove(node->right, key);
            } else {
                Node* merged = merge(node->left, node->right);
                delete node;
                return merged;
            }

            update(node);
            return node;
        }

        // splits a tree based on values less than and greater than or equal a given key
        void split(Node* node, K key, Node*& L, Node*& R) {
            if (node == nullptr) {
                L = nullptr;
                R = nullptr;
                return;
            }

            if (node->key < key) {
                L = node;
                split(node->right, key, L->right, R);
                update(L);
            } else {
                R = node;
                split(node->left, key, L, R->left);
                update(R);
            }
        }

        // merges two trees together, where all keys in L are strictly less than all keys in R
        Node* merge(Node* L, Node* R) {
            if (L == nullptr) return R;
            if (R == nullptr) return L;

            if (L->priority > R->priority) {
                L->right = merge(L->right, R);
                update(L);
                return L;
            } else {
                R->left = merge(L, R->left);
                update(R);
                return R;
            }
        }

        std::mt19937_64 rng{std::random_device{}()};
        uint64_t generate_priority() {
            return rng();
        }

        bool assign(Node* node, const K& key, const V& value) {
            if (node == nullptr) {
                return false;
            }

            bool found;
            if (key < node->key) {
                found = assign(node->left, key, value);
            } else if (node->key < key) {
                found = assign(node->right, key, value);
            } else {
                node->value = value;
                found = true;
            }

            if (found) {
                update(node);
            }
            return found;
        }

        void destroy(Node* node) {
            if (node == nullptr) return;

            destroy(node->left);
            destroy(node->right);

            delete node;
        }

    template <typename Function>
    static void forEachInRange(Node* node, const K& low, const K& high, Function& function) {
            if (node == nullptr) return;

            if (low < node->key) {
                forEachInRange(node->left, low, high, function);
            }

            if (!(node->key < low) && !(high < node->key)) {
                function(node->key, node->value);
            }

            if (node->key < high) {
                forEachInRange(node->right, low, high, function);
            }
        }
    
    public:
        Treap() = default;

        ~Treap() {
            destroy(root);
        }

        Treap(const Treap&) = delete;
        Treap& operator=(const Treap&) = delete;

        // returns the stored size value of the Treap
        size_t size() const {
            return root ? root->size : 0;
        }
        
        // public interface for inserting a key-value pair
        void insert(K key, V value) {
            if (assign(root, key, value)) {
                return;
            }

            Node* newNode = new Node{key, value, generate_priority(), nullptr, nullptr, 1, Aug::identity()};
            update(newNode);
            root = insert(root, newNode);
        }

        // public interface for removing a key-value pair
        void remove(K key) {
            root = remove(root, key);
        }
        
        // finds the value for a given key in the Treap, or null if the key does not exist
        const V* find(K key) const {
            Node* currNode = root;

            while (currNode != nullptr) {
                if (currNode->key < key) {
                    currNode = currNode->right;
                } else if (currNode->key > key) {
                    currNode = currNode->left;
                } else {
                    return &currNode->value;
                }
            }

            return nullptr;
        }

        // returns the key of rank r within the Treap
        K rank(size_t r) const {
            Node* currNode = root;

            if (r >= size()) {
                throw std::out_of_range("rank out of bounds");
            }

            while (currNode != nullptr) {
                size_t leftSize = currNode->left ? currNode->left->size : 0;

                if (r < leftSize) {
                    currNode = currNode->left;
                } else if (r == leftSize) {
                    return currNode->key;
                } else {
                    r -= leftSize + 1;
                    currNode = currNode->right;
                }
            }

            throw std::out_of_range("rank out of bounds");
        }

        template <typename Function>
        void forEachInRange(const K& low, const K& high, Function function) const {
            if (high < low) {
                throw std::invalid_argument("invalid range");
            }

            forEachInRange(root, low, high, function);
        }
};
