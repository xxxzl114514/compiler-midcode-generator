#pragma once

#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

// 变量/符号的类型
enum class VarType {
    I32,
    REF,        // &i32
    MUT_REF,    // &mut i32
    ARRAY,      // [i32; n]
    TUPLE,      // (i32, i32, ...)
    UNKNOWN
};

// 类型兼容性检查辅助函数
inline bool isIntegerType(VarType t) { return t == VarType::I32; }
inline bool isRefType(VarType t) { return t == VarType::REF || t == VarType::MUT_REF; }

// 检查两个类型是否兼容（可赋值）
// 规则：同类型兼容；I32可赋给UNKNOWN（类型推断）；REF可赋给REF
inline bool typesCompatible(VarType assignee, VarType value) {
    if (assignee == value) return true;
    if (assignee == VarType::UNKNOWN) return true;  // 未指定类型可接受任何类型
    if (value == VarType::UNKNOWN) return true;
    // REF 可以接受 MUT_REF（不可变引用可以接受可变引用——Rust核心规则）
    if (assignee == VarType::REF && value == VarType::MUT_REF) return true;
    return false;
}

// 获取类型字符串
inline std::string varTypeToString(VarType t, int arraySize = 0,
                                     const std::vector<VarType>& tupleTypes = {}) {
    switch (t) {
    case VarType::I32:     return "i32";
    case VarType::REF:     return "&i32";
    case VarType::MUT_REF: return "&mut i32";
    case VarType::ARRAY:   return "[i32; " + std::to_string(arraySize) + "]";
    case VarType::TUPLE:   {
        std::string s = "(";
        for (size_t i = 0; i < tupleTypes.size(); i++) {
            if (i > 0) s += ", ";
            s += varTypeToString(tupleTypes[i]);
        }
        s += ")";
        return s;
    }
    case VarType::UNKNOWN: return "unknown";
    default: return "?";
    }
}

// 符号表条目
struct Symbol {
    std::string name;
    VarType type;
    bool isMutable;       // 是否可变
    bool isFunction;      // 是否是函数
    bool isParam;         // 是否是函数参数
    bool isInitialized;   // 是否已初始化（用于使用前检查）

    // 源位置（用于错误报告）
    int declLine;
    int declColumn;

    // 函数专用
    std::vector<VarType> paramTypes;
    std::vector<std::string> paramNames;
    VarType returnType;
    bool hasReturnType;

    // 数组专用
    int arraySize;        // 数组大小

    // 元组专用
    std::vector<VarType> tupleTypes;

    Symbol() : type(VarType::UNKNOWN), isMutable(false), isFunction(false),
        isParam(false), isInitialized(false), declLine(-1), declColumn(-1),
        hasReturnType(false), arraySize(0) {}

    std::string typeToString() const {
        return varTypeToString(type, arraySize, tupleTypes);
    }
};

// 作用域（支持嵌套）
class Scope {
public:
    std::unordered_map<std::string, Symbol> symbols;
    std::shared_ptr<Scope> parent;  // 父作用域
    int depth;  // 作用域深度（0=全局）

    Scope(std::shared_ptr<Scope> p = nullptr, int d = 0) : parent(p), depth(d) {}

    // 在当前作用域或父作用域查找符号
    Symbol* lookup(const std::string& name) {
        auto it = symbols.find(name);
        if (it != symbols.end()) {
            return &it->second;
        }
        if (parent) {
            return parent->lookup(name);
        }
        return nullptr;
    }

    // 仅在当前作用域查找
    Symbol* lookupLocal(const std::string& name) {
        auto it = symbols.find(name);
        if (it != symbols.end()) {
            return &it->second;
        }
        return nullptr;
    }

    // 在当前作用域插入符号
    bool insert(const std::string& name, const Symbol& sym) {
        if (symbols.find(name) != symbols.end()) {
            return false; // 已存在
        }
        symbols[name] = sym;
        return true;
    }
};

// 符号表（管理全局和函数级作用域）
class SymbolTable {
public:
    std::shared_ptr<Scope> globalScope;     // 全局作用域（函数名）
    std::shared_ptr<Scope> currentScope;    // 当前作用域

    SymbolTable() {
        globalScope = std::make_shared<Scope>(nullptr, 0);
        currentScope = globalScope;
    }

    // 进入新作用域
    void enterScope() {
        int newDepth = currentScope->depth + 1;
        currentScope = std::make_shared<Scope>(currentScope, newDepth);
    }

    // 离开当前作用域
    void exitScope() {
        if (currentScope->parent) {
            currentScope = currentScope->parent;
        }
    }

    // 获取当前作用域深度
    int currentDepth() const {
        return currentScope->depth;
    }

    // 在当前作用域插入符号
    bool insert(const std::string& name, const Symbol& sym) {
        return currentScope->insert(name, sym);
    }

    // 在当前及父作用域查找符号
    Symbol* lookup(const std::string& name) {
        return currentScope->lookup(name);
    }

    // 仅在当前作用域查找
    Symbol* lookupLocal(const std::string& name) {
        return currentScope->lookupLocal(name);
    }

    // 在全局作用域插入（用于函数声明）
    bool insertGlobal(const std::string& name, const Symbol& sym) {
        return globalScope->insert(name, sym);
    }

    // 在全局作用域查找
    Symbol* lookupGlobal(const std::string& name) {
        return globalScope->lookup(name);
    }
};

#endif
