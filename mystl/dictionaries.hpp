#pragma once

#include "sequence.hpp"

#include <array>
#include <cstdint>
#include <functional>

namespace mystl {

template<class Key, class Value, class Hash = std::hash<Key>, class Equal = std::equal_to<Key>>
class HashTable {
    struct Entry { Key key; Value value; };
    using Bucket = Vector<Entry>;
    Vector<Bucket> buckets_{8};
    std::size_t size_ = 0;
    Hash hash_{};
    Equal equal_{};

    template<class Buckets>
    static auto& bucket(Buckets& buckets, const Key& key, const Hash& hash) {
        return buckets[hash(key) % buckets.size()];
    }

    void grow() {
        if (buckets_.size() > std::numeric_limits<std::size_t>::max() / 2)
            throw std::length_error("hash table capacity");
        Vector<Bucket> replacement(buckets_.size() * 2);
        for (const auto& chain : buckets_)
            for (const auto& entry : chain) bucket(replacement, entry.key, hash_).push_back(entry);
        buckets_.swap(replacement);
    }

public:
    std::size_t size() const noexcept { return size_; }

    const Value* find(const Key& key) const {
        for (const auto& entry : bucket(buckets_, key, hash_))
            if (equal_(entry.key, key)) return &entry.value;
        return nullptr;
    }

    bool insert_or_assign(Key key, Value value) {
        for (auto& entry : bucket(buckets_, key, hash_)) {
            if (equal_(entry.key, key)) {
                entry.value = std::move(value);
                return false;
            }
        }
        if (size_ >= buckets_.size() - buckets_.size() / 4) grow();
        bucket(buckets_, key, hash_).push_back({std::move(key), std::move(value)});
        ++size_;
        return true;
    }

    bool erase(const Key& key) {
        auto& chain = bucket(buckets_, key, hash_);
        for (std::size_t i = 0; i < chain.size(); ++i) {
            if (!equal_(chain[i].key, key)) continue;
            if (i + 1 < chain.size()) chain[i] = std::move(chain.back());
            chain.pop_back();
            --size_;
            return true;
        }
        return false;
    }
};

template<class Key, class Value, class Compare = std::less<Key>>
class SkipList {
    static constexpr std::size_t max_levels = 20;

    struct Node {
        Key key;
        Value value;
        std::array<Node*, max_levels> next{};
        Node(Key k, Value v) : key(std::move(k)), value(std::move(v)) {}
    };
    using Track = std::array<Node*, max_levels>;
    Track heads_{};
    std::size_t levels_ = 1;
    std::size_t size_ = 0;
    std::uint32_t state_ = 0xB13D5A71u;
    Compare less_{};

    std::size_t choose_height() {
        // A local xorshift generator makes the verification runs reproducible.
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        auto bits = state_;
        std::size_t height = 1;
        while (height < max_levels && (bits & 1u) == 0) {
            ++height;
            bits >>= 1;
        }
        return height;
    }

    Node* locate(const Key& key, Track* previous = nullptr) const {
        Node* before = nullptr;
        for (auto height = levels_; height > 0; --height) {
            const auto level = height - 1;
            Node* next = before ? before->next[level] : heads_[level];
            while (next && less_(next->key, key)) {
                before = next;
                next = before->next[level];
            }
            if (previous) (*previous)[level] = before;
        }
        auto* candidate = before ? before->next[0] : heads_[0];
        return candidate && !less_(key, candidate->key) ? candidate : nullptr;
    }

    Node*& after(Node* node, std::size_t level) { return node ? node->next[level] : heads_[level]; }

public:
    SkipList() = default;
    SkipList(const SkipList&) = delete;
    SkipList& operator=(const SkipList&) = delete;
    ~SkipList() {
        auto* current = heads_[0];
        while (current) {
            auto* next = current->next[0];
            delete current;
            current = next;
        }
    }

    std::size_t size() const noexcept { return size_; }

    const Value* find(const Key& key) const {
        const auto* node = locate(key);
        return node ? &node->value : nullptr;
    }

    bool insert_or_assign(Key key, Value value) {
        Track before{};
        if (auto* node = locate(key, &before)) {
            node->value = std::move(value);
            return false;
        }
        auto node = std::make_unique<Node>(std::move(key), std::move(value));
        const auto height = choose_height();
        if (height > levels_) levels_ = height;
        for (std::size_t i = 0; i < height; ++i) {
            auto& next = after(before[i], i);
            node->next[i] = next;
            next = node.get();
        }
        node.release();
        ++size_;
        return true;
    }

    bool erase(const Key& key) {
        Track before{};
        auto* node = locate(key, &before);
        if (!node) return false;
        for (std::size_t i = 0; i < levels_; ++i) {
            auto& next = after(before[i], i);
            if (next != node) break;
            next = node->next[i];
        }
        while (levels_ > 1 && !heads_[levels_ - 1]) --levels_;
        delete node;
        --size_;
        return true;
    }
};

} // namespace mystl
