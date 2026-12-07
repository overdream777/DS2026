#include "btree.hpp"
#include "dictionaries.hpp"
#include "graph.hpp"
#include "priority.hpp"
#include "search_trees.hpp"
#include "sorting.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

void check(bool result, const char* message) {
    if (!result) throw std::logic_error(message);
}

void sequences() {
    mystl::Vector<std::string> strings;
    strings.push_back("first");
    strings.push_back(strings[0]);
    auto copy = strings;
    copy[0] = "changed";
    check(strings.size() == 2 && strings[0] == "first" && copy.back() == "first", "vector copy");
    auto moved = std::move(copy);
    check(copy.empty() && moved[0] == "changed", "vector move");
    mystl::List<int> list;
    list.push_front(2);
    list.push_front(1);
    list.push_back(3);
    check(list.size() == 3 && list.front() == 1 && list.back() == 3, "list ends");
    list.pop_back();
    check(list.back() == 2, "list backward links");
    list.pop_front();
    list.pop_back();
    check(list.empty(), "list becomes empty");
    list.push_back(4);
    check(list.front() == 4, "list reused");

    mystl::Stack<std::unique_ptr<int>> stack;
    stack.push(std::make_unique<int>(1));
    stack.push(std::make_unique<int>(2));
    check(*stack.pop() == 2 && *stack.pop() == 1 && stack.empty(), "stack LIFO");
    mystl::Queue<int> queue;
    queue.push(1);
    queue.push(2);
    check(queue.pop() == 1, "queue FIFO");
    queue.push(3);
    check(queue.pop() == 2 && queue.pop() == 3 && queue.empty(), "queue interleaving");

    mystl::Bitmap bits(65);
    bits.set(0);
    bits.set(63);
    bits.set(64);
    bits.push_back(false);
    bits.set(63, false);
    check(bits.size() == 66 && bits.test(0) && !bits.test(63) && bits.test(64) && !bits.test(65), "bitmap word boundary");
}

void priority_queues() {
    mystl::BinaryNode<int> tree(2);
    tree.left = std::make_unique<mystl::BinaryNode<int>>(1);
    tree.right = std::make_unique<mystl::BinaryNode<int>>(3);
    std::vector<int> visit_order;
    auto visit = [&visit_order](int value) { visit_order.push_back(value); };
    tree.inorder(visit);
    check(visit_order == std::vector<int>{1, 2, 3}, "binary tree traversal");

    mystl::BinaryHeap<int> binary;
    mystl::LeftistHeap<int> leftist, another;
    std::multiset<int> expected;
    std::mt19937 random(2026);
    for (int i = 0; i < 1500; ++i) {
        const auto value = static_cast<int>(random() % 211);
        expected.insert(value);
        binary.push(value);
        (i % 2 == 0 ? leftist : another).push(value);
    }
    leftist.meld(another);
    check(another.empty(), "leftist heap consumes source");
    for (const auto value : expected) {
        check(binary.top() == value && binary.pop() == value, "binary heap order");
        check(leftist.top() == value && leftist.pop() == value, "leftist heap order");
    }
    check(binary.empty() && leftist.empty(), "heaps become empty");
}

template<class Tree, class Compare = std::less<int>>
void exercise_tree(Tree& tree) {
    std::set<int, Compare> reference;
    std::mt19937 random(1207);
    for (int step = 0; step < 12000; ++step) {
        const auto key = static_cast<int>(random() % 401) - 200;
        switch (random() % 3) {
            case 0: check(tree.insert(key) == reference.insert(key).second, "tree insert"); break;
            case 1: check(tree.erase(key) == (reference.erase(key) == 1), "tree erase"); break;
            default: check(tree.contains(key) == (reference.count(key) == 1), "tree search"); break;
        }
        if (step % 127 == 0) {
            for (int i = -200; i <= 200; ++i)
                check(tree.contains(i) == (reference.count(i) == 1), "tree membership");
        }
    }
    for (const auto key : reference) check(tree.erase(key), "tree drain");
    for (int i = -200; i <= 200; ++i) check(!tree.contains(i), "tree empty search");
}

template<class Tree>
struct CheckedTree {
    Tree tree;
    bool contains(int key) { return tree.contains(key); }
    bool insert(int key) {
        const auto changed = tree.insert(key);
        check(tree.valid(), "tree invariant after insert");
        return changed;
    }
    bool erase(int key) {
        const auto changed = tree.erase(key);
        check(tree.valid(), "tree invariant after erase");
        return changed;
    }
};

void search_trees() {
    mystl::BinarySearchTree<int> bst;
    CheckedTree<mystl::AvlTree<int>> avl;
    mystl::SplayTree<int> splay;
    CheckedTree<mystl::RedBlackTree<int>> red_black;
    CheckedTree<mystl::BTree<int, 2>> b2;
    CheckedTree<mystl::BTree<int, 3, std::greater<int>>> b3_descending;
    exercise_tree(bst);
    exercise_tree(avl);
    exercise_tree(splay);
    exercise_tree(red_black);
    exercise_tree(b2);
    exercise_tree<decltype(b3_descending), std::greater<int>>(b3_descending);
    for (int i = 0; i < 4096; ++i) check(splay.insert(i), "splay increasing inserts");
    check(splay.contains(0) && splay.root_key() && *splay.root_key() == 0, "splay promotion");
}

struct ConstantHash {
    std::size_t operator()(int) const { return 0; }
};

template<class Dictionary>
void exercise_dictionary(Dictionary& dictionary) {
    std::map<int, std::string> reference;
    std::mt19937 random(2027);
    for (int step = 0; step < 6000; ++step) {
        const auto key = static_cast<int>(random() % 513);
        if (random() % 3 == 0) {
            check(dictionary.erase(key) == (reference.erase(key) == 1), "dictionary erase");
        } else {
            const auto value = std::to_string(step);
            check(dictionary.insert_or_assign(key, value) == reference.insert_or_assign(key, value).second,
                  "dictionary insert or update");
        }
        check(dictionary.size() == reference.size(), "dictionary size");
        if (step % 53 == 0) {
            for (int i = 0; i < 513; ++i) {
                const auto expected = reference.find(i);
                const auto* actual = dictionary.find(i);
                check(expected == reference.end() ? !actual : (actual && *actual == expected->second), "dictionary lookup");
            }
        }
    }
}

void graph_and_sort() {
    mystl::MatrixGraph graph(5);
    graph.add_road(0, 1, 10);
    graph.add_road(0, 2, 1);
    graph.add_road(2, 1, 1);
    graph.add_road(1, 3, 2);
    check(graph.fewest_edges(0, 3).distance == 12, "BFS objective");
    check(graph.shortest_distance(0, 3).distance == 4, "Dijkstra objective");
    const auto via = graph.shortest_via(0, 3, 2);
    check(via.distance == 4 && via.vertices.size() == 4 && via.vertices[1] == 2, "via route");
    graph.set_open(1, 2, false);
    check(graph.shortest_distance(3, 0).distance == 12, "symmetric closure");
    graph.set_open(2, 1, true);
    check(graph.shortest_distance(3, 0).distance == 4, "symmetric restoration");
    check(graph.shortest_distance(1, 1).vertices.size() == 1, "same vertex");
    check(!graph.shortest_distance(0, 4).found(), "disconnected vertex");

    std::mt19937 random(12);
    for (std::size_t size = 0; size < 128; ++size) {
        mystl::Vector<int> original;
        std::vector<int> expected;
        for (std::size_t i = 0; i < size; ++i) {
            const auto value = static_cast<int>(random() % 25) - 12;
            original.push_back(value);
            expected.push_back(value);
        }
        std::sort(expected.begin(), expected.end());
        for (auto sort : {mystl::Sort::insertion, mystl::Sort::shell, mystl::Sort::quick,
                          mystl::Sort::merge, mystl::Sort::heap}) {
            auto copy = original;
            mystl::sort(copy, sort, std::less<int>{});
            check(copy.size() == expected.size(), "sort size");
            for (std::size_t i = 0; i < size; ++i) check(copy[i] == expected[i], "sort contents");
        }
    }
}

} // namespace

int main() {
    try {
        sequences();
        priority_queues();
        search_trees();
        mystl::HashTable<int, std::string> hash;
        mystl::HashTable<int, std::string, ConstantHash> collision;
        mystl::SkipList<int, std::string> skip;
        exercise_dictionary(hash);
        exercise_dictionary(collision);
        exercise_dictionary(skip);
        graph_and_sort();
        std::cout << "mystl verification passed\n";
    } catch (const std::exception& error) {
        std::cerr << "mystl verification failed: " << error.what() << '\n';
        return 1;
    }
}
