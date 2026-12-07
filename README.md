# DS2026 算法与数据结构课程实验

四个实验使用 C++17。每个实验独立编译，省略命令行参数即可运行内置小样例。实验源码和报告位于对应的 exp/expN/ 目录。

| 实验 | 源码 | 报告 |
|---|---|---|
| 表达式计算器 | [main.cpp](exp/exp1/main.cpp) | [report.pdf](exp/exp1/report.pdf) |
| Huffman 文本编解码 | [main.cpp](exp/exp2/main.cpp) | [report.pdf](exp/exp2/report.pdf) |
| 中国计量大学校园导航 | [main.cpp](exp/exp3/main.cpp) | [report.pdf](exp/exp3/report.pdf) |
| 百万条计量检测记录排序 | [main.cpp](exp/exp4/main.cpp) | [report.pdf](exp/exp4/report.pdf) |

## 编译和运行

在仓库根目录执行。以下命令适用于安装了 GCC 的 Bash 环境。Windows PowerShell 可逐条执行 g++ 命令，输出名加上 .exe，再用 .\exp1.exe 等命令启动。Windows 终端以 UTF-8 显示中文输出。

~~~sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic exp/exp1/main.cpp -o exp1
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic exp/exp2/main.cpp -o exp2
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic exp/exp3/main.cpp -o exp3
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic exp/exp4/main.cpp -o exp4
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic mystl/verify.cpp -o verify-mystl
./verify-mystl
./exp1
./exp2
./exp3
./exp4
~~~

也可在 Visual Studio 的开发者命令提示符中使用 MSVC。例如，cl /std:c++17 /utf-8 /EHsc /W4 /O2 exp\exp1\main.cpp /Fe:exp1.exe。其余入口替换文件路径和输出名即可。

## 用课程数据验收

在本地解压课程数据包，将包中的 exp/ 合并到仓库根目录。各实验读取 exp/expN/data/。示例数据、生成文件和构建产物保留在本地。

### 实验一

~~~sh
./exp1 exp/exp1/data/expressions.txt
./exp1 --stdin
~~~

每行独立计算。支持十进制小数、空格、括号、四则运算和一元正负号。读到文件末尾或终端 EOF 时结束。8 / 4 / 2 输出 1，1 / (2 - 2) 输出除零错误。

### 实验二

~~~sh
./exp2 --training exp/exp2/data/training_letters.txt "A Custom Text!"
./exp2 --training exp/exp2/data/tiny_aaabbc.txt aaabbc
./exp2 --frequencies exp/exp2/data/avalon_frequencies.txt "Dream!"
./exp2 --text aaaa aa
~~~

文件模式省略待编码文本时，从标准输入读取一行。程序按 ASCII A–Z 统计和编码，统一转成小写。aaabbc 使用 9 位，单字母语料 aaaa 编码 aa 得到 00。演讲参考频数的语料有效载荷为 28,550 位。

### 实验三

~~~sh
./exp3 exp/exp3/data/campus_map.txt
~~~

同一次运行可顺序输入以下命令，也可把命令写入单独的 UTF-8 文本文件，并把文件路径作为地图之后的参数。

~~~text
bfs 01 08
distance 01 08
distance 01 08 02
close 09 30
distance 01 08
distance 08 01
open 30 09
distance 01 08
distance 02 02
distance 01 99
~~~

主地图前三条查询的结果分别为 2 段 440 米、3 段 310 米、5 段 385 米。关闭 09—30 后，双向距离查询均为 440 米。恢复后回到 310 米。换用 campus_map_unreachable.txt 查询 01 到 15 可验证不可达分支。

### 实验四

~~~sh
./exp4 --demo exp/exp4/data/readings_demo.txt
./exp4 sort quick exp/exp4/data/benchmark/random_1000000.txt sorted.txt
./exp4 --benchmark exp/exp4/data/benchmark > benchmark.csv
~~~

sort 的算法参数接受 insertion、shell、quick、merge、heap。输出文件含记录数、原编号、工位和带符号误差。绝对误差相同的记录顺序可不同。空文件样本以首行 0 表示，分位数以 NA 输出。

benchmark 依次运行随机、近乎有序和按工位分段有序的九份输入，每组算法从原始副本开始计时三次并输出中位数。直接插入排序只参加 10,000 条的三组。计时含排序、计数和排序内部的分配，文件读取、副本、校验和打印在计时区间外。一次记录临时量构造或赋值计一次搬移，非自交换计三次，工作数组所有权交换不计搬移。aux_records 表示排序中的辅助记录槽数，快排另有 O(log n) 调用帧。百万条基准的参考汇总为 P50=41、P95=115、P99=156、MAX=1332、OUT=88122，绝对误差单位均为 μm。

## mystl 实现与验证入口

| 头文件 | 数据结构与算法 |
|---|---|
| [sequence.hpp](mystl/sequence.hpp) | 动态向量、双向列表、栈、队列、按字存储的位图 |
| [priority.hpp](mystl/priority.hpp) | 二叉树节点与中序遍历、完全二叉堆优先级队列、可合并左式堆 |
| [graph.hpp](mystl/graph.hpp) | 带权无向邻接矩阵、BFS、Dijkstra 和路径拼接 |
| [search_trees.hpp](mystl/search_trees.hpp) | BST、AVL 树、伸展树、左倾红黑树，均支持插入、查找和删除 |
| [btree.hpp](mystl/btree.hpp) | 最小度数可配置的 B 树，支持查找、插入分裂及删除借位与合并 |
| [dictionaries.hpp](mystl/dictionaries.hpp) | 拉链散列表与跳表字典，支持查找、插入或更新、删除 |
| [sorting.hpp](mystl/sorting.hpp) | 直接插入、2ᵏ−1 增量希尔、三路快排、自底向上归并、堆排序 |

[mystl/verify.cpp](mystl/verify.cpp) 是自编库的统一验证入口。它检查顺序结构及两种堆的基本行为，使用固定种子的操作序列核对搜索树和字典，检查 AVL、红黑树和 B 树的不变量，并验证路线与排序结果。标准库只在验证入口用作参考实现。
