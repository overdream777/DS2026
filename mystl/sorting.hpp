#pragma once

#include "sequence.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace mystl {

enum class Sort { insertion, shell, quick, merge, heap };

inline Sort sort_named(std::string_view name) {
    if (name == "insertion") return Sort::insertion;
    if (name == "shell") return Sort::shell;
    if (name == "quick") return Sort::quick;
    if (name == "merge") return Sort::merge;
    if (name == "heap") return Sort::heap;
    throw std::invalid_argument("排序算法应为 insertion、shell、quick、merge 或 heap");
}

inline const char* sort_name(Sort algorithm) {
    switch (algorithm) {
        case Sort::insertion: return "insertion";
        case Sort::shell: return "shell";
        case Sort::quick: return "quick";
        case Sort::merge: return "merge";
        case Sort::heap: return "heap";
    }
    throw std::invalid_argument("unknown sort");
}

struct SortStats {
    std::uint64_t comparisons = 0;
    std::uint64_t moves = 0;
    std::size_t auxiliary_records = 0;
};

namespace sorting_detail {

template<class T, class Less>
struct Operations {
    Less order;
    SortStats stats;

    bool less(const T& a, const T& b) {
        ++stats.comparisons;
        return order(a, b);
    }
    T take(T&& value) {
        ++stats.moves;
        return std::move(value);
    }
    T copy(const T& value) {
        ++stats.moves;
        return value;
    }
    void move(T& target, T&& source) {
        ++stats.moves;
        target = std::move(source);
    }
    void swap(T& a, T& b) {
        if (&a == &b) return;
        auto temporary = take(std::move(a));
        move(a, std::move(b));
        move(b, std::move(temporary));
    }
};

template<class T, class Less>
void insert_gapped(Vector<T>& values, std::size_t gap, Operations<T, Less>& op) {
    for (auto i = gap; i < values.size(); ++i) {
        if (!op.less(values[i], values[i - gap])) continue;
        auto incoming = op.take(std::move(values[i]));
        auto hole = i;
        do {
            op.move(values[hole], std::move(values[hole - gap]));
            hole -= gap;
        } while (hole >= gap && op.less(incoming, values[hole - gap]));
        op.move(values[hole], std::move(incoming));
    }
}

template<class T, class Less>
std::size_t median_index(const Vector<T>& v, std::size_t a, std::size_t b, std::size_t c,
                         Operations<T, Less>& op) {
    if (op.less(v[b], v[a])) std::swap(a, b);
    if (op.less(v[c], v[b])) std::swap(b, c);
    if (op.less(v[b], v[a])) std::swap(a, b);
    return b;
}

template<class T, class Less>
void quick(Vector<T>& v, std::size_t first, std::size_t last, Operations<T, Less>& op) {
    while (last - first > 1) {
        std::size_t low = first;
        std::size_t high = last;
        {
            const auto pivot = op.copy(v[median_index(v, first, first + (last - first) / 2, last - 1, op)]);
            op.stats.auxiliary_records = std::max(op.stats.auxiliary_records, std::size_t{2});
            auto current = first;
            while (current < high) {
                if (op.less(v[current], pivot)) {
                    op.swap(v[low], v[current]);
                    ++low;
                    ++current;
                } else if (op.less(pivot, v[current])) {
                    --high;
                    op.swap(v[current], v[high]);
                } else {
                    ++current;
                }
            }
        }
        // Only the smaller partition consumes a call frame.
        if (low - first < last - high) {
            if (low - first > 1) quick(v, first, low, op);
            first = high;
        } else {
            if (last - high > 1) quick(v, high, last, op);
            last = low;
        }
    }
}

template<class T, class Less>
void merge(Vector<T>& v, Operations<T, Less>& op) {
    const auto size = v.size();
    Vector<T> buffer(size);
    op.stats.auxiliary_records = size;
    for (std::size_t width = 1; width < size;) {
        for (std::size_t first = 0; first < size;) {
            const auto middle = first + std::min(width, size - first);
            const auto last = middle + std::min(width, size - middle);
            auto left = first;
            auto right = middle;
            for (auto i = first; i < last; ++i) {
                if (left == middle || (right < last && op.less(v[right], v[left])))
                    op.move(buffer[i], std::move(v[right++]));
                else
                    op.move(buffer[i], std::move(v[left++]));
            }
            first = last;
        }
        v.swap(buffer);
        if (width >= size - width) break;
        width *= 2;
    }
}

template<class T, class Less>
void sift_down(Vector<T>& v, std::size_t parent, std::size_t size, Operations<T, Less>& op) {
    while (parent < size / 2) {
        auto child = parent * 2 + 1;
        if (child + 1 < size && op.less(v[child], v[child + 1])) ++child;
        if (!op.less(v[parent], v[child])) return;
        op.swap(v[parent], v[child]);
        parent = child;
    }
}

} // namespace sorting_detail

template<class T, class Less, class Trace>
SortStats sort(Vector<T>& values, Sort algorithm, Less less, Trace trace) {
    sorting_detail::Operations<T, Less> op{less, {}};
    if (values.size() < 2) return op.stats;
    switch (algorithm) {
        case Sort::insertion:
            op.stats.auxiliary_records = 1;
            sorting_detail::insert_gapped(values, 1, op);
            break;
        case Sort::shell: {
            op.stats.auxiliary_records = 1;
            std::size_t gap = 1;
            while (gap < values.size() / 2) gap = 2 * gap + 1;
            for (; gap != 0; gap /= 2) {
                sorting_detail::insert_gapped(values, gap, op);
                trace(gap, values);
            }
            break;
        }
        case Sort::quick:
            sorting_detail::quick(values, 0, values.size(), op);
            break;
        case Sort::merge:
            sorting_detail::merge(values, op);
            break;
        case Sort::heap:
            op.stats.auxiliary_records = 1;
            for (auto parent = values.size() / 2; parent > 0; --parent)
                sorting_detail::sift_down(values, parent - 1, values.size(), op);
            for (auto size = values.size(); size > 1; --size) {
                op.swap(values[0], values[size - 1]);
                sorting_detail::sift_down(values, 0, size - 1, op);
            }
            break;
    }
    return op.stats;
}

template<class T, class Less>
SortStats sort(Vector<T>& values, Sort algorithm, Less less) {
    return sort(values, algorithm, less, [](std::size_t, const Vector<T>&) {});
}

} // namespace mystl
