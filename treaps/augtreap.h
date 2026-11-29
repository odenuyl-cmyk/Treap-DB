#pragma once

#include "treap.h"


template <typename K, typename V, typename Aug = NoAugmentation>
class AugTreap : public Treap<K, V, Aug> {
    private:
        using Node = typename Treap<K, V, Aug>::Node;

        typename Aug::aggregate_type prefixQuery(Node* node, K key) {
            if (node == nullptr) {
                return Aug::identity();
            }

            if (node->key > key) {
                return prefixQuery(node->left, key);
            }

            typename Aug::aggregate_type leftAgg = node->left ? node->left->aggregate : Aug::identity();
            typename Aug::aggregate_type rightAgg = prefixQuery(node->right, key);

            return Aug::combine(leftAgg, node->value, rightAgg);
        }

        typename Aug::aggregate_type suffixQuery(Node* node, K key) {
            if (node == nullptr) {
                return Aug::identity();
            }

            if (node->key < key) {
                return suffixQuery(node->right, key);
            }

            typename Aug::aggregate_type leftAgg = suffixQuery(node->left, key);
            typename Aug::aggregate_type rightAgg = node->right ? node->right->aggregate : Aug::identity();

            return Aug::combine(leftAgg, node->value, rightAgg);
        }

    public:
        AugTreap() = default;

        typename Aug::aggregate_type aggregate() {
            return this->root ? this->root->aggregate : Aug::identity();
        }

        typename Aug::aggregate_type prefixQuery(K key) {
            return prefixQuery(this->root, key);
        }

        typename Aug::aggregate_type suffixQuery(K key) {
            return suffixQuery(this->root, key);
        }

        typename Aug::aggregate_type rangeQuery(K low, K high) {
            if (high < low) {
                throw std::invalid_argument("invalid range");
            }

            Node* node = this->root;
            while (node != nullptr) {
                if (node->key < low) {
                    node = node->right;
                } else if (node->key > high) {
                    node = node->left;
                } else {
                    break;
                }
            }

            if (node == nullptr) {
                return Aug::identity();
            }

            return Aug::combine(suffixQuery(node->left, low), node->value, prefixQuery(node->right, high));
        }

};

