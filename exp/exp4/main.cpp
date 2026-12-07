#include "../../mystl/sorting.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {

using mystl::Sort;
using Clock = std::chrono::steady_clock;

struct Reading {
    std::uint32_t id = 0;
    std::uint32_t station = 0;
    std::int64_t error = 0;
};

using Readings = mystl::Vector<Reading>;

std::uint64_t absolute(std::int64_t value) {
    return value < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(value)
                     : static_cast<std::uint64_t>(value);
}

bool less_error(const Reading& a, const Reading& b) { return absolute(a.error) < absolute(b.error); }

Readings read_records(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("无法打开记录文件 " + path.u8string());
    if (input.peek() == 0xEF) {
        char bom[3]{};
        input.read(bom, 3);
        if (std::string(bom, 3) != "\xEF\xBB\xBF") throw std::runtime_error("数据文件头无效");
    }
    long long count;
    if (!(input >> count) || count < 0 || count > std::numeric_limits<std::uint32_t>::max())
        throw std::runtime_error("记录数无效");
    Readings result;
    result.reserve(static_cast<std::size_t>(count));
    mystl::Bitmap seen(static_cast<std::size_t>(count));
    for (long long i = 0; i < count; ++i) {
        long long id, station;
        std::int64_t error;
        if (!(input >> id >> station >> error))
            throw std::runtime_error("记录字段无效，序号 " + std::to_string(i + 1));
        if (id < 1 || id > count || station < 1 || station > 64)
            throw std::runtime_error("编号或工位超出范围");
        const auto index = static_cast<std::size_t>(id - 1);
        if (seen.test(index)) throw std::runtime_error("编号重复");
        seen.set(index);
        result.push_back({static_cast<std::uint32_t>(id), static_cast<std::uint32_t>(station), error});
    }
    std::string extra;
    if (input >> extra) throw std::runtime_error("记录数多于表头");
    if (input.bad()) throw std::runtime_error("读取记录失败");
    return result;
}

mystl::Vector<std::size_t> index_by_id(const Readings& original) {
    mystl::Vector<std::size_t> index(original.size());
    for (std::size_t i = 0; i < original.size(); ++i) index[original[i].id - 1] = i;
    return index;
}

void verify(const Readings& sorted, const Readings& original, const mystl::Vector<std::size_t>& index) {
    if (sorted.size() != original.size()) throw std::logic_error("排序后记录数变化");
    mystl::Bitmap seen(sorted.size());
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        const auto& entry = sorted[i];
        if (entry.id == 0 || entry.id > original.size() || seen.test(entry.id - 1))
            throw std::logic_error("排序后编号丢失或重复");
        seen.set(entry.id - 1);
        const auto& source = original[index[entry.id - 1]];
        if (entry.station != source.station || entry.error != source.error)
            throw std::logic_error("排序后记录字段改变");
        if (i > 0 && less_error(entry, sorted[i - 1])) throw std::logic_error("排序顺序错误");
    }
}

void export_records(const std::filesystem::path& path, const Readings& sorted) {
    std::ofstream output(path);
    if (!output) throw std::runtime_error("无法创建排序结果 " + path.u8string());
    output << sorted.size() << '\n';
    for (const auto& r : sorted) output << r.id << ' ' << r.station << ' ' << r.error << '\n';
    output.close();
    if (!output) throw std::runtime_error("写入排序结果失败");
}

struct Summary {
    std::uint64_t p50 = 0, p95 = 0, p99 = 0, maximum = 0;
    std::size_t out = 0;
};

Summary summarize(const Readings& values) {
    if (values.empty()) return {};
    auto percentile = [&values](std::uint64_t percentage) {
        const auto rank = (percentage * values.size() + 99) / 100;
        return absolute(values[static_cast<std::size_t>(rank - 1)].error);
    };
    Summary result{percentile(50), percentile(95), percentile(99), absolute(values.back().error), 0};
    for (const auto& value : values) if (absolute(value.error) > 100) ++result.out;
    return result;
}

void print_summary(const Readings& values) {
    if (values.empty()) {
        std::cout << "N=0 P50=NA P95=NA P99=NA MAX=NA OUT=0\n";
        return;
    }
    const auto s = summarize(values);
    std::cout << "N=" << values.size() << " P50=" << s.p50 << " P95=" << s.p95
              << " P99=" << s.p99 << " MAX=" << s.maximum << " OUT=" << s.out << '\n';
}

void demo(const Readings& original) {
    auto readings = original;
    const auto print_pass = [](std::size_t gap, const Readings& values) {
        std::cout << "gap=" << gap;
        for (const auto& reading : values) std::cout << ' ' << absolute(reading.error);
        std::cout << '\n';
    };
    mystl::sort(readings, Sort::shell, less_error, print_pass);
    verify(readings, original, index_by_id(original));
    print_summary(readings);
}

void bench_group(const std::filesystem::path& directory, const std::string& pattern, std::uint32_t size) {
    const auto path = directory / (pattern + "_" + std::to_string(size) + ".txt");
    const auto original = read_records(path);
    if (original.size() != size) throw std::runtime_error("基准规模与文件名不符");
    const auto index = index_by_id(original);
    for (const auto algorithm : {Sort::shell, Sort::quick, Sort::merge, Sort::heap, Sort::insertion}) {
        if (algorithm == Sort::insertion && size != 10000) continue;
        std::array<double, 3> times{};
        mystl::SortStats stats;
        Summary result;
        for (auto& milliseconds : times) {
            auto work = original;
            const auto start = Clock::now();
            stats = mystl::sort(work, algorithm, less_error);
            const auto finish = Clock::now();
            milliseconds = std::chrono::duration<double, std::milli>(finish - start).count();
            verify(work, original, index);
            result = summarize(work);
        }
        std::sort(times.begin(), times.end());
        std::cout << size << ',' << pattern << ',' << mystl::sort_name(algorithm) << ','
                  << std::fixed << std::setprecision(3) << times[1] << ','
                  << stats.comparisons << ',' << stats.moves << ',' << stats.auxiliary_records << ','
                  << result.p50 << ',' << result.p95 << ',' << result.p99 << ','
                  << result.maximum << ',' << result.out << '\n';
    }
}

void benchmark(const std::filesystem::path& directory) {
    std::cout << "n,pattern,algorithm,median_ms,comparisons,moves,aux_records,p50,p95,p99,max,out\n";
    for (const std::uint32_t size : {10000u, 100000u, 1000000u})
        for (const char* pattern : {"random", "nearly_sorted", "by_station"})
            bench_group(directory, pattern, size);
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            Readings sample;
            for (const auto error : {8, -1, 7, -2, 6, -3, 5, -4}) {
                const auto id = static_cast<std::uint32_t>(sample.size() + 1);
                sample.push_back({id, 1 + (id - 1) % 2, error});
            }
            demo(sample);
        } else if (argc == 3 && std::string(argv[1]) == "--demo") {
            demo(read_records(std::filesystem::u8path(argv[2])));
        } else if (argc == 3 && std::string(argv[1]) == "--benchmark") {
            benchmark(std::filesystem::u8path(argv[2]));
        } else if (argc == 5 && std::string(argv[1]) == "sort") {
            const auto algorithm = mystl::sort_named(argv[2]);
            const auto original = read_records(std::filesystem::u8path(argv[3]));
            auto sorted = original;
            mystl::sort(sorted, algorithm, less_error);
            verify(sorted, original, index_by_id(original));
            export_records(std::filesystem::u8path(argv[4]), sorted);
            print_summary(sorted);
        } else {
            throw std::runtime_error(
                "用法：exp4 [--demo 文件 | --benchmark 目录 | sort 算法 输入文件 输出文件]");
        }
    } catch (const std::exception& error) {
        std::cerr << "错误：" << error.what() << '\n';
        return 1;
    }
}
