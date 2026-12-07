#include "../../mystl/priority.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

using Count = std::uint64_t;
using Frequencies = std::array<Count, 26>;
using Node = mystl::BinaryNode<int>;
using Tree = std::unique_ptr<Node>;
using Codes = std::array<std::string, 26>;

int letter_index(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a';
    return -1;
}

Frequencies count_letters(std::istream& input) {
    Frequencies counts{};
    char c;
    while (input.get(c)) {
        const int index = letter_index(c);
        if (index >= 0) ++counts[index];
    }
    if (input.bad()) throw std::runtime_error("读取语料失败");
    return counts;
}

Frequencies read_frequencies(std::istream& input) {
    Frequencies counts{};
    mystl::Bitmap seen(26);
    std::string line;
    while (std::getline(input, line)) {
        if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        std::istringstream row(line);
        char letter;
        std::string token, extra;
        if (!(row >> letter)) continue;
        if (letter < 'a' || letter > 'z' || !(row >> token) || (row >> extra)
            || token.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("频数行格式错误");
        const auto index = static_cast<std::size_t>(letter_index(letter));
        if (seen.test(index)) throw std::runtime_error("重复字母");
        seen.set(index);
        counts[index] = std::stoull(token);
    }
    if (input.bad()) throw std::runtime_error("读取频数失败");
    return counts;
}

struct Entry {
    Count weight;
    int first_letter;
    Tree tree;
};

struct Earlier {
    bool operator()(const Entry& a, const Entry& b) const {
        if (a.weight != b.weight) return a.weight < b.weight;
        return a.first_letter < b.first_letter;
    }
};

Tree build_tree(const Frequencies& counts) {
    mystl::BinaryHeap<Entry, Earlier> pending;
    for (int i = 0; i < 26; ++i)
        if (counts[i] != 0) pending.push({counts[i], i, std::make_unique<Node>(i)});
    if (pending.empty()) throw std::runtime_error("空语料，没有可编码的字母");
    while (pending.size() > 1) {
        auto left = pending.pop();
        auto right = pending.pop();
        if (left.weight > std::numeric_limits<Count>::max() - right.weight)
            throw std::runtime_error("字母频数总和超出范围");
        auto parent = std::make_unique<Node>(-1);
        parent->left = std::move(left.tree);
        parent->right = std::move(right.tree);
        pending.push({left.weight + right.weight, std::min(left.first_letter, right.first_letter),
                      std::move(parent)});
    }
    return pending.pop().tree;
}

void write_codes(const Node& node, std::string& prefix, Codes& codes) {
    if (node.value >= 0) {
        codes[node.value] = prefix.empty() ? "0" : prefix;
        return;
    }
    prefix.push_back('0');
    write_codes(*node.left, prefix, codes);
    prefix.back() = '1';
    write_codes(*node.right, prefix, codes);
    prefix.pop_back();
}

mystl::Bitmap encode(const std::string& filtered, const Codes& codes) {
    mystl::Bitmap bits;
    for (char c : filtered) {
        const auto& code = codes[letter_index(c)];
        if (code.empty()) throw std::runtime_error(std::string("码表未收录字母 ") + c);
        for (char bit : code) bits.push_back(bit == '1');
    }
    return bits;
}

std::string decode(const mystl::Bitmap& bits, const Node& root) {
    std::string text;
    const Node* current = &root;
    for (std::size_t i = 0; i < bits.size(); ++i) {
        const bool bit = bits.test(i);
        if (root.value >= 0) {
            if (bit) throw std::runtime_error("单字母码表只能解码 0");
        } else {
            current = bit ? current->right.get() : current->left.get();
        }
        if (current->value >= 0) {
            text += static_cast<char>('a' + current->value);
            current = &root;
        }
    }
    if (current != &root) throw std::runtime_error("位串在码字中间结束");
    return text;
}

void demonstrate(const Frequencies& counts, const std::string& text) {
    const auto tree = build_tree(counts);
    Codes codes{};
    std::string prefix, filtered;
    write_codes(*tree, prefix, codes);
    for (char c : text) {
        const auto index = letter_index(c);
        if (index >= 0) filtered += static_cast<char>('a' + index);
    }
    const auto bits = encode(filtered, codes);
    const auto decoded = decode(bits, *tree);
    if (decoded != filtered) throw std::logic_error("Huffman 回验失败");

    Count letters = 0;
    Count payload = 0;
    for (int i = 0; i < 26; ++i) {
        if (counts[i] == 0) continue;
        const auto length = codes[i].size();
        if (counts[i] > (std::numeric_limits<Count>::max() - payload) / length)
            throw std::runtime_error("语料有效位数超出范围");
        letters += counts[i];
        payload += counts[i] * length;
        std::cout << static_cast<char>('a' + i) << ' ' << counts[i] << ' ' << codes[i] << '\n';
    }
    std::cout << "位串 ";
    for (std::size_t i = 0; i < bits.size(); ++i) std::cout << (bits.test(i) ? '1' : '0');
    std::cout << "\n有效位数 " << bits.size() << "\n解码文本 " << decoded
              << "\n语料字母数 " << letters << "\n语料有效载荷 " << payload << " 位\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1 || (argc == 4 && std::string(argv[1]) == "--text")) {
            std::istringstream training(argc == 1 ? "aaabbc" : argv[2]);
            demonstrate(count_letters(training), argc == 1 ? "aaabbc" : argv[3]);
            return 0;
        }
        if (argc < 3 || argc > 4) throw std::runtime_error(
            "用法：exp2 [--training 文件 [文本] | --frequencies 文件 [文本] | --text 语料 文本]");
        const std::string mode = argv[1];
        if (mode != "--training" && mode != "--frequencies") throw std::runtime_error("未知输入模式");
        std::ifstream training(argv[2], std::ios::binary);
        if (!training) throw std::runtime_error("无法打开语料文件");
        const auto counts = mode == "--training" ? count_letters(training) : read_frequencies(training);
        std::string text;
        if (argc == 4) text = argv[3];
        else if (!std::getline(std::cin, text)) throw std::runtime_error("请输入一行待编码文本");
        demonstrate(counts, text);
    } catch (const std::exception& error) {
        std::cerr << "错误：" << error.what() << '\n';
        return 1;
    }
}
