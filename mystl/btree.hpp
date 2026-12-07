#pragma once

#include "sequence.hpp"

#include <functional>

namespace mystl {

template<class Key, std::size_t Degree = 3, class Compare = std::less<Key>>
class BTree {
    static_assert(Degree >= 2 && Degree <= (std::numeric_limits<std::size_t>::max() / 2));
    struct Node {
        Vector<Key> keys;
        Vector<std::unique_ptr<Node>> children;

        explicit Node(bool leaf) {
            keys.reserve(2 * Degree - 1);
            if (!leaf) children.reserve(2 * Degree);
        }
        bool leaf() const noexcept { return children.empty(); }
    };
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare less_{};

    template<class T>
    static void insert_at(Vector<T>& values, std::size_t index, T value) {
        values.push_back(std::move(value));
        for (auto i = values.size() - 1; i > index; --i) std::swap(values[i], values[i - 1]);
    }

    template<class T>
    static void erase_at(Vector<T>& values, std::size_t index) {
        for (auto i = index + 1; i < values.size(); ++i) values[i - 1] = std::move(values[i]);
        values.pop_back();
    }

    static bool full(const Node& node) { return node.keys.size() == 2 * Degree - 1; }
    bool equal(const Key& a, const Key& b) const { return !less_(a, b) && !less_(b, a); }

    std::size_t lower_index(const Node& node, const Key& key) const {
        std::size_t first = 0;
        auto last = node.keys.size();
        while (first < last) {
            const auto middle = first + (last - first) / 2;
            if (less_(node.keys[middle], key)) first = middle + 1;
            else last = middle;
        }
        return first;
    }

    static void split(Node& parent, std::size_t index) {
        auto& left = *parent.children[index];
        auto right = std::make_unique<Node>(left.leaf());
        for (auto i = Degree; i < left.keys.size(); ++i) right->keys.push_back(std::move(left.keys[i]));
        for (auto i = Degree; i < left.children.size(); ++i)
            right->children.push_back(std::move(left.children[i]));
        Key middle = std::move(left.keys[Degree - 1]);
        while (left.keys.size() >= Degree) left.keys.pop_back();
        while (left.children.size() > Degree) left.children.pop_back();
        insert_at(parent.keys, index, std::move(middle));
        insert_at(parent.children, index + 1, std::move(right));
    }

    void insert_nonfull(Node& node, const Key& key) {
        auto index = lower_index(node, key);
        if (node.leaf()) {
            insert_at(node.keys, index, key);
            return;
        }
        if (full(*node.children[index])) {
            split(node, index);
            if (less_(node.keys[index], key)) ++index;
        }
        insert_nonfull(*node.children[index], key);
    }

    static void borrow_left(Node& parent, std::size_t index) {
        auto& child = *parent.children[index];
        auto& sibling = *parent.children[index - 1];
        insert_at(child.keys, 0, std::move(parent.keys[index - 1]));
        parent.keys[index - 1] = std::move(sibling.keys.back());
        sibling.keys.pop_back();
        if (!sibling.leaf()) {
            insert_at(child.children, 0, std::move(sibling.children.back()));
            sibling.children.pop_back();
        }
    }

    static void borrow_right(Node& parent, std::size_t index) {
        auto& child = *parent.children[index];
        auto& sibling = *parent.children[index + 1];
        child.keys.push_back(std::move(parent.keys[index]));
        parent.keys[index] = std::move(sibling.keys[0]);
        erase_at(sibling.keys, 0);
        if (!sibling.leaf()) {
            child.children.push_back(std::move(sibling.children[0]));
            erase_at(sibling.children, 0);
        }
    }

    static Node& merge(Node& parent, std::size_t index) {
        auto& left = *parent.children[index];
        auto& right = *parent.children[index + 1];
        left.keys.push_back(std::move(parent.keys[index]));
        for (auto& key : right.keys) left.keys.push_back(std::move(key));
        for (auto& child : right.children) left.children.push_back(std::move(child));
        erase_at(parent.keys, index);
        erase_at(parent.children, index + 1);
        return left;
    }

    void erase_at_node(Node& node, const Key& key) {
        const auto index = lower_index(node, key);
        const bool found = index < node.keys.size() && equal(node.keys[index], key);
        if (node.leaf()) {
            if (found) erase_at(node.keys, index);
            return;
        }

        if (found) {
            auto& left = *node.children[index];
            auto& right = *node.children[index + 1];
            if (left.keys.size() >= Degree) {
                auto* predecessor = &left;
                while (!predecessor->leaf()) predecessor = predecessor->children.back().get();
                const Key replacement = predecessor->keys.back();
                node.keys[index] = replacement;
                erase_at_node(left, replacement);
            } else if (right.keys.size() >= Degree) {
                auto* successor = &right;
                while (!successor->leaf()) successor = successor->children[0].get();
                const Key replacement = successor->keys[0];
                node.keys[index] = replacement;
                erase_at_node(right, replacement);
            } else erase_at_node(merge(node, index), key);
            return;
        }

        auto& child = *node.children[index];
        if (child.keys.size() == Degree - 1) {
            if (index > 0 && node.children[index - 1]->keys.size() >= Degree) borrow_left(node, index);
            else if (index + 1 < node.children.size() && node.children[index + 1]->keys.size() >= Degree)
                borrow_right(node, index);
            else {
                const auto merge_index = index + 1 < node.children.size() ? index : index - 1;
                erase_at_node(merge(node, merge_index), key);
                return;
            }
        }
        erase_at_node(child, key);
    }

    int check(const Node& node, const Key* low, const Key* high, bool root) const {
        const auto count = node.keys.size();
        if (count < (root ? 1 : Degree - 1) || count > 2 * Degree - 1) return -1;
        if ((low && !less_(*low, node.keys[0])) || (high && !less_(node.keys.back(), *high))) return -1;
        for (std::size_t i = 1; i < count; ++i)
            if (!less_(node.keys[i - 1], node.keys[i])) return -1;
        if (node.leaf()) return 0;
        if (node.children.size() != count + 1) return -1;

        int depth = -1;
        for (std::size_t i = 0; i <= count; ++i) {
            const auto* child_low = i == 0 ? low : &node.keys[i - 1];
            const auto* child_high = i == count ? high : &node.keys[i];
            const int next = check(*node.children[i], child_low, child_high, false);
            if (next < 0 || (i != 0 && next != depth)) return -1;
            depth = next;
        }
        return depth + 1;
    }

public:
    bool contains(const Key& key) const {
        auto* node = root_.get();
        while (node) {
            const auto index = lower_index(*node, key);
            if (index < node->keys.size() && equal(node->keys[index], key)) return true;
            if (node->leaf()) return false;
            node = node->children[index].get();
        }
        return false;
    }

    bool insert(const Key& key) {
        if (contains(key)) return false;
        if (!root_) root_ = std::make_unique<Node>(true);
        if (full(*root_)) {
            auto parent = std::make_unique<Node>(false);
            parent->children.push_back(std::move(root_));
            split(*parent, 0);
            root_ = std::move(parent);
        }
        insert_nonfull(*root_, key);
        return true;
    }

    bool erase(const Key& key) {
        if (!contains(key)) return false;
        erase_at_node(*root_, key);
        if (root_->keys.empty()) {
            auto old = std::move(root_);
            if (!old->leaf()) root_ = std::move(old->children[0]);
        }
        return true;
    }

    bool valid() const { return !root_ || check(*root_, nullptr, nullptr, true) >= 0; }
};

} // namespace mystl
