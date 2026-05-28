#pragma once

#ifndef SEMANTIC_ANALYZER_H
#define SEMANTIC_ANALYZER_H

#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <stack>
#include <unordered_set>

#include "parser.h"
#include "symbol_table.h"
#include "error_reporter.h"

// 语义分析器 —— 对AST进行独立的语义检查遍
// 检查项包括：
//   1. 变量使用前声明检查
//   2. 重复声明检查（同一作用域）
//   3. 重复函数定义检查
//   4. 类型兼容性检查（赋值、运算、返回、参数）
//   5. 可变性检查（不可变变量赋值）
//   6. 函数调用参数数量和类型检查
//   7. break/continue 上下文检查
//   8. return 类型匹配检查
//   9. 未初始化变量使用检查
//   10. 引用/解引用有效性检查

class SemanticAnalyzer {
public:
    ErrorReporter reporter;     // 错误报告器
    SymbolTable symtab;         // 语义分析专用符号表

    // 当前上下文
    std::string currentFunc;                // 当前正在分析的函数名
    VarType currentFuncReturnType;          // 当前函数的返回类型
    bool currentFuncHasReturnType;          // 当前函数是否有返回类型
    bool currentFuncHasExplicitReturn;      // 当前函数是否有显式return

    // break/continue 上下文栈
    struct LoopContext {
        bool isLoop;  // 是否在循环内
    };
    std::stack<LoopContext> loopStack;

    // 用于跟踪哪些变量在当前函数中被初始化
    std::unordered_set<std::string> initializedInFunc;

    SemanticAnalyzer() : currentFuncHasReturnType(false),
                         currentFuncHasExplicitReturn(false) {}

    //==========================================================================
    // 顶层入口
    //==========================================================================
    void analyze(std::shared_ptr<ASTNode> ast);

    //==========================================================================
    // 辅助方法
    //==========================================================================
    int parseIntValue(std::shared_ptr<ASTNode> node);
    std::string getIdentifierName(std::shared_ptr<ASTNode> node);
    VarType astTypeToVarType(std::shared_ptr<ASTNode> typeNode);

    // 从AST节点获取行号列号（尽力而为）
    int getNodeLine(std::shared_ptr<ASTNode> node);
    int getNodeColumn(std::shared_ptr<ASTNode> node);

    //==========================================================================
    // 各语言结构的语义检查
    //==========================================================================

    // === 程序结构 ===
    void checkProgram(std::shared_ptr<ASTNode> node);

    // === 函数 ===
    void checkFunctionDeclaration(std::shared_ptr<ASTNode> node);
    void checkFunctionHead(std::shared_ptr<ASTNode> funcHead,
                           std::string& funcName,
                           std::vector<std::pair<std::string, VarType>>& params,
                           bool& hasReturnType, VarType& returnType);
    void checkParamList(std::shared_ptr<ASTNode> node,
                        std::vector<std::pair<std::string, VarType>>& params);
    std::pair<std::string, VarType> checkParam(std::shared_ptr<ASTNode> node);

    // === 语句块 ===
    void checkStatementBlock(std::shared_ptr<ASTNode> node);

    // === 变量声明 ===
    void checkVariableDeclarationStatement(std::shared_ptr<ASTNode> node);

    // === 赋值 ===
    void checkAssignmentStatement(std::shared_ptr<ASTNode> node);

    // === 表达式（返回表达式的类型） ===
    VarType checkExpression(std::shared_ptr<ASTNode> node);
    VarType checkAdditiveExpression(std::shared_ptr<ASTNode> node);
    VarType checkTerm(std::shared_ptr<ASTNode> node);
    VarType checkFactor(std::shared_ptr<ASTNode> node);
    VarType checkComparisonExpr(std::shared_ptr<ASTNode> node);

    // === 函数调用 ===
    VarType checkCallExpression(std::shared_ptr<ASTNode> node);

    // === 左值（赋值左侧） ===
    VarType checkLValue(std::shared_ptr<ASTNode> lvalueNode,
                        bool isWrite,  // true=写入(赋值), false=读取
                        const std::string& varName = "");

    // === 控制流 ===
    void checkIfStatement(std::shared_ptr<ASTNode> node);
    void checkWhileStatement(std::shared_ptr<ASTNode> node);
    void checkForStatement(std::shared_ptr<ASTNode> node);
    void checkLoopStatement(std::shared_ptr<ASTNode> node);
    void checkBreakStatement(std::shared_ptr<ASTNode> node);
    void checkContinueStatement(std::shared_ptr<ASTNode> node);
    void checkReturnStatement(std::shared_ptr<ASTNode> node);

    // === 数组/元组 ===
    VarType checkArrayExpression(std::shared_ptr<ASTNode> node);
};

#endif
