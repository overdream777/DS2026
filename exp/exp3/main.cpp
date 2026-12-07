#include "../../mystl/graph.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

using Graph = mystl::MatrixGraph;

struct Place {
    std::string id;
    std::string name;
};

struct Campus {
    mystl::Vector<Place> places;
    Graph graph;

    explicit Campus(std::size_t count) : graph(count) { places.reserve(count); }

    std::size_t position(const std::string& id) const {
        for (std::size_t i = 0; i < places.size(); ++i)
            if (places[i].id == id) return i;
        throw std::runtime_error("无效地点编号 " + id);
    }
};

Campus read_map(std::istream& input) {
    long long places;
    long long roads;
    if (input.peek() == 0xEF) {
        char bom[3]{};
        input.read(bom, 3);
        if (std::string(bom, 3) != "\xEF\xBB\xBF") throw std::runtime_error("地图文件头无效");
    }
    if (!(input >> places >> roads) || places <= 0 || roads < 0
        || static_cast<unsigned long long>(places) > std::numeric_limits<std::size_t>::max())
        throw std::runtime_error("地图表头无效");
    Campus campus(static_cast<std::size_t>(places));
    for (long long i = 0; i < places; ++i) {
        Place place;
        if (!(input >> place.id >> place.name)) throw std::runtime_error("地点记录不完整");
        for (const auto& other : campus.places)
            if (other.id == place.id) throw std::runtime_error("重复地点编号 " + place.id);
        campus.places.push_back(std::move(place));
    }
    for (long long i = 0; i < roads; ++i) {
        std::string from, to;
        Graph::Distance distance;
        if (!(input >> from >> to >> distance)) throw std::runtime_error("道路记录不完整或距离无效");
        campus.graph.add_road(campus.position(from), campus.position(to), distance);
    }
    std::string extra;
    if (input >> extra) throw std::runtime_error("地图记录多于表头所列");
    if (input.bad()) throw std::runtime_error("读取地图失败");
    return campus;
}

void show_route(const Campus& campus, const Graph::Route& route) {
    if (!route.found()) {
        std::cout << "终点不可达\n";
        return;
    }
    for (std::size_t i = 0; i < route.vertices.size(); ++i) {
        if (i != 0) std::cout << " → ";
        const auto& place = campus.places[route.vertices[i]];
        std::cout << place.id << ' ' << place.name;
    }
    std::cout << '\n' << route.vertices.size() - 1 << " 段，" << route.distance << " 米\n";
}

void execute(Campus& campus, const std::string& line) {
    try {
        std::istringstream query(line);
        std::string action, from, to, stop, extra;
        if (!(query >> action)) return;
        if (action != "bfs" && action != "distance" && action != "close" && action != "open")
            throw std::runtime_error("命令应为 bfs、distance、close 或 open");
        if (!(query >> from >> to)) throw std::runtime_error("命令需要两个地点编号");
        const bool via = static_cast<bool>(query >> stop);
        if ((via && action != "distance") || (query >> extra))
            throw std::runtime_error("只有 distance 可以指定一个经停点");
        const auto start = campus.position(from);
        const auto end = campus.position(to);
        if (action == "close" || action == "open") {
            const bool open = action == "open";
            campus.graph.set_open(start, end, open);
            std::cout << (open ? "已恢复 " : "已关闭 ") << from << " — " << to << '\n';
        } else if (action == "bfs") {
            show_route(campus, campus.graph.fewest_edges(start, end));
        } else if (via) {
            show_route(campus, campus.graph.shortest_via(start, end, campus.position(stop)));
        } else {
            show_route(campus, campus.graph.shortest_distance(start, end));
        }
    } catch (const std::exception& error) {
        std::cout << "错误：" << error.what() << '\n';
    }
}

void demo() {
    // A small graph that preserves the three alternatives in the assignment examples.
    std::istringstream input(
        "8 8\n01 西区正门\n02 明德南楼\n04 闻厅\n06 翔宇楼\n08 逸夫图书馆\n"
        "09 方圆广场\n15 天健体育馆\n30 方圆广场北侧路口\n"
        "01 02 90\n02 04 55\n04 09 80\n01 06 100\n06 08 340\n"
        "01 09 150\n09 30 75\n30 08 85\n");
    auto campus = read_map(input);
    for (const char* query : {"bfs 01 08", "distance 01 08", "distance 01 08 02",
                             "close 09 30", "distance 01 08", "distance 08 01",
                             "open 09 30", "distance 01 08", "distance 02 02",
                             "distance 01 99", "distance 01 15"}) {
        std::cout << "> " << query << '\n';
        execute(campus, query);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            demo();
        } else if (argc == 2 || argc == 3) {
            std::ifstream input(argv[1]);
            if (!input) throw std::runtime_error("无法打开地图");
            auto campus = read_map(input);
            std::ifstream commands;
            if (argc == 3) {
                commands.open(argv[2]);
                if (!commands) throw std::runtime_error("无法打开命令文件");
            }
            auto& queries = argc == 3 ? static_cast<std::istream&>(commands) : std::cin;
            std::string line;
            while (std::getline(queries, line)) execute(campus, line);
            if (queries.bad()) throw std::runtime_error("读取命令失败");
        } else {
            throw std::runtime_error("用法：exp3 [地图文件 [命令文件]]");
        }
    } catch (const std::exception& error) {
        std::cerr << "错误：" << error.what() << '\n';
        return 1;
    }
}
