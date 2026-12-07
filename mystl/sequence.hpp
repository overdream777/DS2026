#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>

namespace mystl {

template<class T>
class Vector {
    using Allocator = std::allocator<T>;
    using Traits = std::allocator_traits<Allocator>;
    Allocator allocator_;
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;

    void release() noexcept {
        clear();
        if (data_) Traits::deallocate(allocator_, data_, capacity_);
    }

    std::size_t next_capacity() const {
        const auto limit = Traits::max_size(allocator_);
        if (size_ == limit) throw std::length_error("vector capacity");
        return capacity_ == 0 ? 1 : (capacity_ > limit / 2 ? limit : capacity_ * 2);
    }

public:
    Vector() = default;

    explicit Vector(std::size_t count, const T& value = T()) {
        reserve(count);
        try {
            while (size_ < count) push_back(value);
        } catch (...) {
            release();
            throw;
        }
    }

    Vector(const Vector& other) {
        reserve(other.size_);
        try {
            for (const auto& value : other) push_back(value);
        } catch (...) {
            release();
            throw;
        }
    }

    Vector(Vector&& other) noexcept { swap(other); }
    Vector& operator=(Vector other) { swap(other); return *this; }
    ~Vector() { release(); }

    void swap(Vector& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    T* begin() noexcept { return data_; }
    const T* begin() const noexcept { return data_; }
    T* end() noexcept { return size_ == 0 ? data_ : data_ + size_; }
    const T* end() const noexcept { return size_ == 0 ? data_ : data_ + size_; }
    T& operator[](std::size_t i) noexcept { return data_[i]; }
    const T& operator[](std::size_t i) const noexcept { return data_[i]; }
    T& back() { return data_[size_ - 1]; }
    const T& back() const { return data_[size_ - 1]; }

    void reserve(std::size_t capacity) {
        if (capacity <= capacity_) return;
        if (capacity > Traits::max_size(allocator_)) throw std::length_error("vector capacity");
        auto* storage = Traits::allocate(allocator_, capacity);
        std::size_t made = 0;
        try {
            for (; made < size_; ++made)
                Traits::construct(allocator_, storage + made, std::move_if_noexcept(data_[made]));
        } catch (...) {
            while (made) Traits::destroy(allocator_, storage + --made);
            Traits::deallocate(allocator_, storage, capacity);
            throw;
        }
        release();
        data_ = storage;
        size_ = made;
        capacity_ = capacity;
    }

    template<class... Args>
    T& emplace_back(Args&&... args) {
        if (size_ == capacity_) {
            // Construct before relocating existing elements, including aliased arguments.
            T value(std::forward<Args>(args)...);
            reserve(next_capacity());
            Traits::construct(allocator_, data_ + size_, std::move_if_noexcept(value));
        } else {
            Traits::construct(allocator_, data_ + size_, std::forward<Args>(args)...);
        }
        return data_[size_++];
    }

    void push_back(const T& value) { emplace_back(value); }
    void push_back(T&& value) { emplace_back(std::move(value)); }
    void pop_back() noexcept { Traits::destroy(allocator_, data_ + --size_); }
    void clear() noexcept { while (size_) pop_back(); }
};

template<class T>
class List {
    struct Node {
        T value;
        Node* prev = nullptr;
        Node* next = nullptr;
        explicit Node(T data) : value(std::move(data)) {}
    };
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;

public:
    List() = default;
    List(const List&) = delete;
    List& operator=(const List&) = delete;
    ~List() { while (!empty()) pop_front(); }

    bool empty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }
    T& front() {
        if (empty()) throw std::out_of_range("empty list");
        return head_->value;
    }
    T& back() {
        if (empty()) throw std::out_of_range("empty list");
        return tail_->value;
    }
    void push_front(T value) {
        auto* node = new Node(std::move(value));
        node->next = head_;
        if (head_) head_->prev = node;
        else tail_ = node;
        head_ = node;
        ++size_;
    }
    void push_back(T value) {
        auto* node = new Node(std::move(value));
        node->prev = tail_;
        if (tail_) tail_->next = node;
        else head_ = node;
        tail_ = node;
        ++size_;
    }
    void pop_front() noexcept {
        if (!head_) return;
        auto* node = head_;
        head_ = node->next;
        if (head_) head_->prev = nullptr;
        else tail_ = nullptr;
        delete node;
        --size_;
    }
    void pop_back() noexcept {
        if (!tail_) return;
        auto* node = tail_;
        tail_ = node->prev;
        if (tail_) tail_->next = nullptr;
        else head_ = nullptr;
        delete node;
        --size_;
    }
};

template<class T>
class Stack {
    Vector<T> elements_;
public:
    bool empty() const noexcept { return elements_.empty(); }
    const T& top() const {
        if (empty()) throw std::out_of_range("empty stack");
        return elements_.back();
    }
    void push(T value) { elements_.push_back(std::move(value)); }
    T pop() {
        T value = std::move_if_noexcept(top_for_pop());
        elements_.pop_back();
        return value;
    }
private:
    T& top_for_pop() {
        if (empty()) throw std::out_of_range("empty stack");
        return elements_.back();
    }
};

template<class T>
class Queue {
    List<T> elements_;
public:
    bool empty() const noexcept { return elements_.empty(); }
    void push(T value) { elements_.push_back(std::move(value)); }
    T pop() {
        T value = std::move_if_noexcept(elements_.front());
        elements_.pop_front();
        return value;
    }
};

class Bitmap {
    using Word = unsigned long long;
    static constexpr std::size_t width = std::numeric_limits<Word>::digits;
    Vector<Word> words_;
    std::size_t size_ = 0;

    static Word mask(std::size_t index) { return Word{1} << (index % width); }

public:
    explicit Bitmap(std::size_t size = 0)
        : words_(size / width + (size % width != 0), 0), size_(size) {}

    std::size_t size() const noexcept { return size_; }

    bool test(std::size_t index) const {
        if (index >= size_) throw std::out_of_range("bitmap index");
        return (words_[index / width] & mask(index)) != 0;
    }

    void set(std::size_t index, bool value = true) {
        if (index >= size_) throw std::out_of_range("bitmap index");
        auto& word = words_[index / width];
        if (value) word |= mask(index);
        else word &= ~mask(index);
    }

    void push_back(bool value) {
        if (size_ == std::numeric_limits<std::size_t>::max()) throw std::length_error("bitmap size");
        if (size_ % width == 0) words_.push_back(0);
        ++size_;
        set(size_ - 1, value);
    }
};

} // namespace mystl
