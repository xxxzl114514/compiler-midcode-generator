#pragma once

#ifndef ERROR_REPORTER_H
#define ERROR_REPORTER_H

#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>

// 语义错误类型
enum class SemErrorType {
    UNDECLARED_VARIABLE,       // 使用未声明的变量
    REDECLARED_VARIABLE,       // 同一作用域内重复声明
    DUPLICATE_FUNCTION,        // 重复函数定义
    NOT_MUTABLE,               // 对不可变变量赋值
    TYPE_MISMATCH,             // 类型不匹配（赋值/运算/返回/参数）
    WRONG_ARG_COUNT,           // 函数调用参数数量错误
    UNDECLARED_FUNCTION,       // 调用未声明的函数
    BREAK_OUTSIDE_LOOP,        // 在循环外用break
    CONTINUE_OUTSIDE_LOOP,     // 在循环外用continue
    RETURN_TYPE_MISMATCH,      // 返回类型与函数声明不匹配
    MISSING_RETURN,            // 有返回类型的函数缺少return
    UNINITIALIZED_VARIABLE,    // 使用未初始化的变量
    CANNOT_MUTATE_REF,         // 对不可变引用进行可变操作
    INVALID_DEREF,             // 对非引用类型解引用
    DIVISION_BY_ZERO,          // 除零检查（警告）
    UNREACHABLE_CODE,          // 不可达代码（警告）
    BIND_IMMUTABLE_TO_MUT,     // 将不可变变量绑定到可变引用
};

// 单条语义错误
struct SemanticError {
    SemErrorType type;
    std::string message;
    int line;
    int column;
    bool isWarning;  // true=警告, false=错误

    SemanticError(SemErrorType t, const std::string& msg,
                  int l = -1, int c = -1, bool warn = false)
        : type(t), message(msg), line(l), column(c), isWarning(warn) {}
};

// 错误报告器：收集所有语义错误，统一输出
class ErrorReporter {
public:
    std::vector<SemanticError> errors;
    std::vector<SemanticError> warnings;

    ErrorReporter() {}

    // 添加一个错误
    void error(SemErrorType type, const std::string& msg,
               int line = -1, int col = -1) {
        errors.emplace_back(type, msg, line, col, false);
    }

    // 添加一个警告
    void warning(SemErrorType type, const std::string& msg,
                 int line = -1, int col = -1) {
        warnings.emplace_back(type, msg, line, col, true);
    }

    // 是否有错误
    bool hasErrors() const {
        return !errors.empty();
    }

    // 是否有警告
    bool hasWarnings() const {
        return !warnings.empty();
    }

    // 错误+警告总数
    size_t totalCount() const {
        return errors.size() + warnings.size();
    }

    // 打印所有错误和警告
    void print(std::ostream& out = std::cout) const {
        if (errors.empty() && warnings.empty()) {
            out << "\n" << std::string(80, '=') << std::endl;
            out << "  Semantic Analysis: No errors found." << std::endl;
            out << std::string(80, '=') << std::endl;
            return;
        }

        out << "\n" << std::string(80, '=') << std::endl;
        out << "  语义错误检测报告" << std::endl;
        out << std::string(80, '=') << std::endl;

        if (!errors.empty()) {
            out << "\n  Errors (" << errors.size() << "):" << std::endl;
            out << std::string(80, '-') << std::endl;
            for (size_t i = 0; i < errors.size(); i++) {
                const auto& e = errors[i];
                out << "  [" << (i + 1) << "] Error";
                if (e.line >= 0) {
                    out << " at line " << e.line;
                    if (e.column >= 0) out << ", column " << e.column;
                }
                out << ": " << e.message << std::endl;
            }
        }

        if (!warnings.empty()) {
            out << "\n  Warnings (" << warnings.size() << "):" << std::endl;
            out << std::string(80, '-') << std::endl;
            for (size_t i = 0; i < warnings.size(); i++) {
                const auto& w = warnings[i];
                out << "  [" << (i + 1) << "] Warning";
                if (w.line >= 0) {
                    out << " at line " << w.line;
                    if (w.column >= 0) out << ", column " << w.column;
                }
                out << ": " << w.message << std::endl;
            }
        }

        out << std::string(80, '=') << std::endl;
    }
};

#endif
