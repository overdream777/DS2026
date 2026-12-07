#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>

namespace mystl {
namespace tree_detail {

template<class Key>
struct Node {
    Key key;
    std::unique_ptr<Node> left, right;
    int height = 1;

    explicit Node(const Key& value) : key(value) {}
};

template<class Link>
void rotate_left(Link& node) {
    auto promoted = std::move(node->right);
    node->right = std::move(promoted->left);
    promoted->left = std::move(node);
    node = std::move(promoted);
}

template<class Link>
void rotate_right(Link& node) {
    auto promoted = std::move(node->left);
    node->left = std::move(promoted->right);
    promoted->right = std::move(node);
    node = std::move(promoted);
}

template<class Key, class Link, class Compare>
bool contains(const Link& root, const Key& key, const Compare& less) {
    const auto* node = root.get();
    while (node) {
        if (less(key, node->key)) node = node->left.get();
        else if (less(node->key, key)) node = node->right.get();
        else return true;
    }
    return false;
}

template<class Link>
void clear(Link& root) noexcept {
    // A plain search tree can have a linear-height path.
    while (root) {
        if (root->left) rotate_right(root);
        else {
            auto next = std::move(root->right);
            root = std::move(next);
        }
    }
}

} // namespace tree_detail

template<class Key, class Compare = std::less<Key>>
class BinarySearchTree {
    using Node = tree_detail::Node<Key>;
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare less_{};

    Link* position(const Key& key) {
        auto* link = &root_;
        while (*link) {
            if (less_(key, (*link)->key)) link = &(*link)->left;
            else if (less_((*link)->key, key)) link = &(*link)->right;
            else break;
        }
        return link;
    }

public:
    ~BinarySearchTree() { tree_detail::clear(root_); }

    bool contains(const Key& key) const { return tree_detail::contains(root_, key, less_); }

    bool insert(const Key& key) {
        auto* link = position(key);
        if (*link) return false;
        *link = std::make_unique<Node>(key);
        return true;
    }

    bool erase(const Key& key) {
        auto* link = position(key);
        if (!*link) return false;
        auto old = std::move(*link);
        if (!old->left) *link = std::move(old->right);
        else if (!old->right) *link = std::move(old->left);
        else {
            auto* next = &old->right;
            while ((*next)->left) next = &(*next)->left;
            auto successor = std::move(*next);
            *next = std::move(successor->right);
            successor->left = std::move(old->left);
            successor->right = std::move(old->right);
            *link = std::move(successor);
        }
        return true;
    }
};

template<class Key, class Compare = std::less<Key>>
class AvlTree {
    using Node = tree_detail::Node<Key>;
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare less_{};

    static int height(const Link& node) { return node ? node->height : 0; }

    static void update(const Link& node) {
        node->height = 1 + std::max(height(node->left), height(node->right));
    }

    static int balance(const Link& node) { return height(node->left) - height(node->right); }

    static void rotate_left(Link& node) {
        tree_detail::rotate_left(node);
        update(node->left);
        update(node);
    }

    static void rotate_right(Link& node) {
        tree_detail::rotate_right(node);
        update(node->right);
        update(node);
    }

    static void restore(Link& node) {
        if (!node) return;
        update(node);
        const auto difference = balance(node);
        if (difference > 1) {
            if (balance(node->left) < 0) rotate_left(node->left);
            rotate_right(node);
        } else if (difference < -1) {
            if (balance(node->right) > 0) rotate_right(node->right);
            rotate_left(node);
        }
    }

    bool insert(Link& node, const Key& key) {
        if (!node) {
            node = std::make_unique<Node>(key);
            return true;
        }
        bool changed;
        if (less_(key, node->key)) changed = insert(node->left, key);
        else if (less_(node->key, key)) changed = insert(node->right, key);
        else return false;
        if (changed) restore(node);
        return changed;
    }

    static Link extract_min(Link& node) {
        if (!node->left) {
            auto minimum = std::move(node);
            node = std::move(minimum->right);
            return minimum;
        }
        auto minimum = extract_min(node->left);
        restore(node);
        return minimum;
    }

    bool erase(Link& node, const Key& key) {
        if (!node) return false;
        bool changed = true;
        if (less_(key, node->key)) changed = erase(node->left, key);
        else if (less_(node->key, key)) changed = erase(node->right, key);
        else {
            auto old = std::move(node);
            if (!old->left) node = std::move(old->right);
            else if (!old->right) node = std::move(old->left);
            else {
                node = extract_min(old->right);
                node->right = std::move(old->right);
                node->left = std::move(old->left);
            }
        }
        if (changed) restore(node);
        return changed;
    }

    int check(const Link& node, const Key* low, const Key* high) const {
        if (!node) return 0;
        if ((low && !less_(*low, node->key)) || (high && !less_(node->key, *high))) return -1;
        const auto left = check(node->left, low, &node->key);
        const auto right = check(node->right, &node->key, high);
        if (left < 0 || right < 0 || left - right > 1 || right - left > 1
            || node->height != std::max(left, right) + 1) return -1;
        return node->height;
    }

public:
    bool contains(const Key& key) const { return tree_detail::contains(root_, key, less_); }
    bool insert(const Key& key) { return insert(root_, key); }
    bool erase(const Key& key) { return erase(root_, key); }
    bool valid() const { return check(root_, nullptr, nullptr) >= 0; }
};

template<class Key, class Compare = std::less<Key>>
class SplayTree {
    using Node = tree_detail::Node<Key>;
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare less_{};

    bool equal(const Key& a, const Key& b) const { return !less_(a, b) && !less_(b, a); }

    void splay(const Key& key) {
        if (!root_) return;
        Link smaller, larger;
        Link* smaller_tail = &smaller;
        Link* larger_tail = &larger;
        while (true) {
            if (less_(key, root_->key)) {
                if (!root_->left) break;
                if (less_(key, root_->left->key)) tree_detail::rotate_right(root_);
                if (!root_->left) break;
                auto next = std::move(root_->left);
                *larger_tail = std::move(root_);
                larger_tail = &(*larger_tail)->left;
                root_ = std::move(next);
            } else if (less_(root_->key, key)) {
                if (!root_->right) break;
                if (less_(root_->right->key, key)) tree_detail::rotate_left(root_);
                if (!root_->right) break;
                auto next = std::move(root_->right);
                *smaller_tail = std::move(root_);
                smaller_tail = &(*smaller_tail)->right;
                root_ = std::move(next);
            } else break;
        }
        *smaller_tail = std::move(root_->left);
        *larger_tail = std::move(root_->right);
        root_->left = std::move(smaller);
        root_->right = std::move(larger);
    }

public:
    ~SplayTree() { tree_detail::clear(root_); }

    const Key* root_key() const noexcept { return root_ ? &root_->key : nullptr; }

    bool contains(const Key& key) {
        splay(key);
        return root_ && equal(root_->key, key);
    }

    bool insert(const Key& key) {
        if (contains(key)) return false;
        auto node = std::make_unique<Node>(key);
        if (root_ && less_(key, root_->key)) {
            node->left = std::move(root_->left);
            node->right = std::move(root_);
        } else if (root_) {
            node->right = std::move(root_->right);
            node->left = std::move(root_);
        }
        root_ = std::move(node);
        return true;
    }

    bool erase(const Key& key) {
        if (!contains(key)) return false;
        auto old = std::move(root_);
        root_ = std::move(old->left);
        if (!root_) root_ = std::move(old->right);
        else {
            splay(old->key);
            root_->right = std::move(old->right);
        }
        return true;
    }
};

template<class Key, class Compare = std::less<Key>>
class RedBlackTree {
    struct Node {
        Key key;
        std::unique_ptr<Node> left, right;
        bool red = true;
        explicit Node(const Key& value) : key(value) {}
    };
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare less_{};

    static bool red(const Link& node) { return node && node->red; }

    static void rotate_left(Link& node) {
        tree_detail::rotate_left(node);
        node->red = node->left->red;
        node->left->red = true;
    }

    static void rotate_right(Link& node) {
        tree_detail::rotate_right(node);
        node->red = node->right->red;
        node->right->red = true;
    }

    static void flip_colors(Link& node) {
        node->red = !node->red;
        node->left->red = !node->left->red;
        node->right->red = !node->right->red;
    }

    static void restore(Link& node) {
        if (red(node->right) && !red(node->left)) rotate_left(node);
        if (red(node->left) && red(node->left->left)) rotate_right(node);
        if (red(node->left) && red(node->right)) flip_colors(node);
    }

    static void move_red_left(Link& node) {
        flip_colors(node);
        if (red(node->right->left)) {
            rotate_right(node->right);
            rotate_left(node);
            flip_colors(node);
        }
    }

    static void move_red_right(Link& node) {
        flip_colors(node);
        if (red(node->left->left)) {
            rotate_right(node);
            flip_colors(node);
        }
    }

    bool insert(Link& node, const Key& key) {
        if (!node) {
            node = std::make_unique<Node>(key);
            return true;
        }
        bool changed;
        if (less_(key, node->key)) changed = insert(node->left, key);
        else if (less_(node->key, key)) changed = insert(node->right, key);
        else return false;
        if (changed) restore(node);
        return changed;
    }

    static void erase_min(Link& node) {
        if (!node->left) {
            node.reset();
            return;
        }
        if (!red(node->left) && !red(node->left->left)) move_red_left(node);
        erase_min(node->left);
        restore(node);
    }

    void erase(Link& node, const Key& key) {
        if (less_(key, node->key)) {
            if (!red(node->left) && !red(node->left->left)) move_red_left(node);
            erase(node->left, key);
        } else {
            if (red(node->left)) rotate_right(node);
            if (!less_(node->key, key) && !node->right) {
                node.reset();
                return;
            }
            if (!red(node->right) && !red(node->right->left)) move_red_right(node);
            if (!less_(node->key, key)) {
                const Node* successor = node->right.get();
                while (successor->left) successor = successor->left.get();
                node->key = successor->key;
                erase_min(node->right);
            } else {
                erase(node->right, key);
            }
        }
        restore(node);
    }

    int check(const Link& node, const Key* low, const Key* high) const {
        if (!node) return 0;
        if (red(node->right) || (node->red && red(node->left))
            || (low && !less_(*low, node->key)) || (high && !less_(node->key, *high))) return -1;
        const auto left = check(node->left, low, &node->key);
        const auto right = check(node->right, &node->key, high);
        if (left < 0 || left != right) return -1;
        return left + (node->red ? 0 : 1);
    }

public:
    bool contains(const Key& key) const { return tree_detail::contains(root_, key, less_); }

    bool insert(const Key& key) {
        const bool changed = insert(root_, key);
        root_->red = false;
        return changed;
    }

    bool erase(const Key& key) {
        if (!contains(key)) return false;
        if (!red(root_->left) && !red(root_->right)) root_->red = true;
        erase(root_, key);
        if (root_) root_->red = false;
        return true;
    }

    bool valid() const { return !red(root_) && check(root_, nullptr, nullptr) >= 0; }
};

} // namespace mystl
