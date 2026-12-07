#pragma once

#include "sequence.hpp"

#include <cstdint>
#include <limits>

namespace mystl {

class MatrixGraph {
public:
    using Index = std::size_t;
    using Distance = std::int64_t;
    static constexpr Distance unreachable = std::numeric_limits<Distance>::max();

    struct Route {
        Vector<Index> vertices;
        Distance distance = 0;
        bool found() const noexcept { return !vertices.empty(); }
    };

private:
    struct Edge {
        Distance distance = 0;
        bool open = false;
    };
    Index size_;
    Vector<Edge> edges_;

    static Index cells(Index size) {
        if (size == 0 || size > std::numeric_limits<Index>::max() / size)
            throw std::length_error("graph size");
        return size * size;
    }

    void check(Index vertex) const {
        if (vertex >= size_) throw std::out_of_range("graph vertex");
    }
    Edge& edge(Index from, Index to) { return edges_[from * size_ + to]; }
    const Edge& edge(Index from, Index to) const { return edges_[from * size_ + to]; }

    Route build_route(Index start, Index end, const Vector<Index>& previous) const {
        if (start != end && previous[end] == size_) return {};
        Vector<Index> reversed;
        Distance sum = 0;
        for (auto current = end; current != start;) {
            reversed.push_back(current);
            const auto parent = previous[current];
            sum += edge(parent, current).distance;
            current = parent;
        }
        Route route;
        route.vertices.reserve(reversed.size() + 1);
        route.vertices.push_back(start);
        while (!reversed.empty()) {
            route.vertices.push_back(reversed.back());
            reversed.pop_back();
        }
        route.distance = sum;
        return route;
    }

public:
    explicit MatrixGraph(Index size) : size_(size), edges_(cells(size)) {}

    void add_road(Index from, Index to, Distance distance) {
        check(from);
        check(to);
        if (from == to || distance <= 0 ||
            distance > (unreachable - 1) / static_cast<Distance>(size_))
            throw std::invalid_argument("无效道路端点或距离");
        if (edge(from, to).distance != 0) throw std::invalid_argument("重复道路");
        edge(from, to) = edge(to, from) = Edge{distance, true};
    }

    void set_open(Index from, Index to, bool open) {
        check(from);
        check(to);
        if (edge(from, to).distance == 0) throw std::invalid_argument("道路不存在");
        edge(from, to).open = edge(to, from).open = open;
    }

    Route fewest_edges(Index start, Index end) const {
        check(start);
        check(end);
        Vector<Index> previous(size_, size_);
        previous[start] = start;
        Queue<Index> frontier;
        frontier.push(start);
        while (!frontier.empty()) {
            const auto vertex = frontier.pop();
            if (vertex == end) break;
            for (Index to = 0; to < size_; ++to) {
                if (previous[to] == size_ && edge(vertex, to).open) {
                    previous[to] = vertex;
                    frontier.push(to);
                }
            }
        }
        return build_route(start, end, previous);
    }

    Route shortest_distance(Index start, Index end) const {
        check(start);
        check(end);
        Vector<Index> previous(size_, size_);
        Vector<Distance> distances(size_, unreachable);
        Bitmap finalized(size_);
        distances[start] = 0;
        for (Index step = 0; step < size_; ++step) {
            Index next = size_;
            for (Index v = 0; v < size_; ++v) {
                if (!finalized.test(v) && distances[v] < (next == size_ ? unreachable : distances[next]))
                    next = v;
            }
            if (next == size_ || next == end) break;
            finalized.set(next);
            for (Index to = 0; to < size_; ++to) {
                const auto& road = edge(next, to);
                if (!road.open || finalized.test(to)) continue;
                const auto candidate = distances[next] + road.distance;
                if (candidate < distances[to]) {
                    distances[to] = candidate;
                    previous[to] = next;
                }
            }
        }
        return build_route(start, end, previous);
    }

    Route shortest_via(Index start, Index end, Index stop) const {
        auto first = shortest_distance(start, stop);
        if (!first.found()) return {};
        auto second = shortest_distance(stop, end);
        if (!second.found()) return {};
        if (first.distance > unreachable - second.distance) throw std::overflow_error("路线距离超出范围");
        first.distance += second.distance;
        for (Index i = 1; i < second.vertices.size(); ++i) first.vertices.push_back(second.vertices[i]);
        return first;
    }
};

} // namespace mystl
