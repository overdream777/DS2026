#pragma once

#include "sequence.hpp"

#include <functional>

namespace mystl {

template<class T>
struct BinaryNode {
    T value;
    std::unique_ptr<BinaryNode> left;
    std::unique_ptr<BinaryNode> right;

    explicit BinaryNode(T data) : value(std::move(data)) {}

    template<class Visitor>
    void inorder(Visitor& visit) const {
        if (left) left->inorder(visit);
        visit(value);
        if (right) right->inorder(visit);
    }
};

// Compare(a, b) means a has higher priority than b.
template<class T, class Compare = std::less<T>>
class BinaryHeap {
    Vector<T> values_;
    Compare precedes_{};

public:
    bool empty() const noexcept { return values_.empty(); }
    std::size_t size() const noexcept { return values_.size(); }

    const T& top() const {
        if (empty()) throw std::out_of_range("empty heap");
        return values_[0];
    }

    void push(T value) {
        values_.push_back(std::move(value));
        auto child = values_.size() - 1;
        while (child != 0) {
            const auto parent = (child - 1) / 2;
            if (!precedes_(values_[child], values_[parent])) break;
            std::swap(values_[child], values_[parent]);
            child = parent;
        }
    }

    T pop() {
        if (empty()) throw std::out_of_range("empty heap");
        T result = std::move(values_[0]);
        if (values_.size() > 1) values_[0] = std::move(values_.back());
        values_.pop_back();
        std::size_t parent = 0;
        while (parent < values_.size() / 2) {
            auto child = parent * 2 + 1;
            if (child + 1 < values_.size() && precedes_(values_[child + 1], values_[child])) ++child;
            if (!precedes_(values_[child], values_[parent])) break;
            std::swap(values_[child], values_[parent]);
            parent = child;
        }
        return result;
    }
};

template<class T, class Compare = std::less<T>>
class LeftistHeap {
    struct Node {
        T value;
        std::unique_ptr<Node> left, right;
        std::size_t rank = 1;
        explicit Node(T data) : value(std::move(data)) {}
    };
    using Link = std::unique_ptr<Node>;
    Link root_;
    Compare precedes_{};

    static std::size_t rank(const Link& node) { return node ? node->rank : 0; }

    Link merge(Link first, Link second) {
        if (!first) return second;
        if (!second) return first;
        if (precedes_(second->value, first->value)) std::swap(first, second);
        first->right = merge(std::move(first->right), std::move(second));
        if (rank(first->left) < rank(first->right)) std::swap(first->left, first->right);
        first->rank = rank(first->right) + 1;
        return first;
    }

public:
    bool empty() const noexcept { return !root_; }
    void meld(LeftistHeap& other) {
        if (this != &other) root_ = merge(std::move(root_), std::move(other.root_));
    }
    void push(T value) {
        auto node = std::make_unique<Node>(std::move(value));
        root_ = merge(std::move(root_), std::move(node));
    }
    const T& top() const {
        if (!root_) throw std::out_of_range("empty leftist heap");
        return root_->value;
    }
    T pop() {
        if (!root_) throw std::out_of_range("empty leftist heap");
        T result = std::move(root_->value);
        auto old = std::move(root_);
        root_ = merge(std::move(old->left), std::move(old->right));
        return result;
    }
};

} // namespace mystl
