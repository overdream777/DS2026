#include "../../mystl/sequence.hpp"

#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }
bool binary(char c) { return c == '+' || c == '-' || c == '*' || c == '/'; }

int precedence(char op) {
    if (op == 'P' || op == 'N') return 3;
    if (op == '*' || op == '/') return 2;
    if (op == '+' || op == '-') return 1;
    return 0;
}

void reduce(mystl::Stack<double>& values, char op) {
    if (values.empty()) throw std::runtime_error("缺少操作数");
    const double right = values.pop();
    if (op == 'P' || op == 'N') {
        values.push(op == 'N' ? -right : right);
        return;
    }
    if (values.empty()) throw std::runtime_error("缺少操作数");
    const double left = values.pop();
    double result = 0;
    switch (op) {
        case '+': result = left + right; break;
        case '-': result = left - right; break;
        case '*': result = left * right; break;
        case '/':
            if (right == 0) throw std::runtime_error("除零");
            result = left / right;
            break;
        default: throw std::logic_error("unknown operator");
    }
    if (!std::isfinite(result)) throw std::runtime_error("结果超出数值范围");
    values.push(result);
}

double evaluate(const std::string& line) {
    mystl::Stack<double> values;
    mystl::Stack<char> operators;
    bool expecting_operand = true;
    for (std::size_t i = 0; i < line.size();) {
        const char token = line[i];
        if (std::isspace(static_cast<unsigned char>(token))) {
            ++i;
            continue;
        }
        if (digit(token) || token == '.') {
            if (!expecting_operand) throw std::runtime_error("缺少运算符");
            const auto begin = i;
            while (i < line.size() && digit(line[i])) ++i;
            if (i < line.size() && line[i] == '.') {
                ++i;
                while (i < line.size() && digit(line[i])) ++i;
            }
            if (i < line.size() && line[i] == '.') throw std::runtime_error("小数格式错误");
            if (i == begin + 1 && token == '.') throw std::runtime_error("小数格式错误");
            std::istringstream number(line.substr(begin, i - begin));
            double value;
            if (!(number >> value) || !std::isfinite(value)) throw std::runtime_error("数值超出范围");
            values.push(value);
            expecting_operand = false;
            continue;
        }
        ++i;
        if (token == '(') {
            if (!expecting_operand) throw std::runtime_error("左括号前缺少运算符");
            operators.push(token);
        } else if (token == ')') {
            if (expecting_operand) throw std::runtime_error("右括号前缺少操作数");
            while (!operators.empty() && operators.top() != '(') reduce(values, operators.pop());
            if (operators.empty()) throw std::runtime_error("括号不匹配");
            operators.pop();
        } else if (binary(token)) {
            if (expecting_operand) {
                if (token != '+' && token != '-') throw std::runtime_error("缺少操作数");
                operators.push(token == '-' ? 'N' : 'P');
                continue;
            }
            while (!operators.empty() && precedence(operators.top()) >= precedence(token))
                reduce(values, operators.pop());
            operators.push(token);
            expecting_operand = true;
        } else {
            throw std::runtime_error("非法字符，字节位置 " + std::to_string(i));
        }
    }
    if (expecting_operand) throw std::runtime_error("缺少操作数");
    while (!operators.empty()) {
        const auto op = operators.pop();
        if (op == '(') throw std::runtime_error("括号不匹配");
        reduce(values, op);
    }
    const auto result = values.pop();
    if (!values.empty()) throw std::runtime_error("缺少运算符");
    return result == 0 ? 0 : result;
}

void print_result(const std::string& expression) {
    try {
        const double result = evaluate(expression);
        std::cout << std::setprecision(15) << result << '\n';
    } catch (const std::runtime_error& error) {
        std::cout << "错误：" << error.what() << '\n';
    }
}

void process(std::istream& input) {
    std::string line;
    bool first = true;
    while (std::getline(input, line)) {
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        first = false;
        print_result(line);
    }
    if (input.bad()) throw std::runtime_error("读取输入失败");
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            for (const char* example : {"2 + 3 * (4 - 1)", "8 / 4 / 2", "10.5 + 0.5",
                                        "1 / (2 - 2)", "(1 + 2", "3 +", "2 + a", "2 * -(3 + 4)"}) {
                std::cout << example << " => ";
                print_result(example);
            }
        } else if (argc == 2 && std::string(argv[1]) == "--stdin") {
            process(std::cin);
        } else if (argc == 2) {
            std::ifstream input(argv[1]);
            if (!input) throw std::runtime_error("无法打开表达式文件");
            process(input);
        } else {
            throw std::runtime_error("用法：exp1 [--stdin | 表达式文件]");
        }
    } catch (const std::exception& error) {
        std::cerr << "错误：" << error.what() << '\n';
        return 1;
    }
}
