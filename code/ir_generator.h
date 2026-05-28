#pragma once

#ifndef IR_GENERATOR_H

#define IR_GENERATOR_H



#include <iostream>

#include <string>

#include <vector>

#include <memory>

#include <stack>

#include <sstream>



#include "parser.h"

#include "ir.h"

#include "symbol_table.h"
#include "error_reporter.h"



// 中间代码生成器

class IRGenerator {

public:

    IRProgram ir;              // 生成的IR程序
    SymbolTable symtab;        // 符号表

    ErrorReporter reporter;    // 错误报告器（IR生成阶段的补充检查）

    std::string currentFunc;   // 当前函数名



    // 用于 break/continue 的标签栈

    // 对于 while/loop: startLabel == continueLabel

    // 对于 for: startLabel != continueLabel (continue 跳转到 increment 部分)

    struct LoopLabels {

        std::string startLabel;     // 循环起始标签（条件检查）

        std::string endLabel;       // 循环结束标签（break 跳转目标）

        std::string continueLabel;  // continue 跳转目标

    };

    std::stack<LoopLabels> loopStack;



    // 用于 break with value 的临时变量（block/loop 作为表达式时）

    std::string breakValueTemp;  // 当前上下文中 break expr 的值存放处



    IRGenerator() {}



    //==========================================================================

    // 顶层：生成整个程序的IR

    //==========================================================================

    void generate(std::shared_ptr<ASTNode> ast);



    //==========================================================================

    // 辅助方法

    //==========================================================================

    int parseIntValue(std::shared_ptr<ASTNode> node);

    std::string getIdentifierName(std::shared_ptr<ASTNode> node);

    VarType astTypeToVarType(std::shared_ptr<ASTNode> typeNode);

    std::string genUniqueLabel(const std::string& prefix = "L");



    //==========================================================================

    // AST遍历生成IR

    //==========================================================================



    // === 函数相关 ===

    void genFunctionDeclaration(std::shared_ptr<ASTNode> node);

    void genFunctionHead(std::shared_ptr<ASTNode> node,

        std::string& funcName, std::vector<std::pair<std::string, VarType>>& params,

        bool& hasReturnType, VarType& returnType);

    void genParamList(std::shared_ptr<ASTNode> node,

        std::vector<std::pair<std::string, VarType>>& params);

    std::pair<std::string, VarType> genParam(std::shared_ptr<ASTNode> node);



    // === 语句块和语句 ===

    void genStatementBlock(std::shared_ptr<ASTNode> node);

    void genStatement(std::shared_ptr<ASTNode> node);

    // 返回语句块作为表达式时的结果临时变量名

    std::string genStatementBlockExpr(std::shared_ptr<ASTNode> node);



    // === 变量声明和赋值 ===

    void genVariableDeclarationStatement(std::shared_ptr<ASTNode> node);

    void genAssignmentStatement(std::shared_ptr<ASTNode> node);

    void genLValueStore(std::shared_ptr<ASTNode> lvalueNode, const std::string& valueTemp);

    // 返回lvalue的基础变量名（对于简单变量）或生成读取代码并返回临时变量

    std::string genLValueRead(std::shared_ptr<ASTNode> lvalueNode);



    // === 表达式（返回存放结果的临时变量名或字面量） ===

    std::string genExpression(std::shared_ptr<ASTNode> node);

    std::string genAdditiveExpression(std::shared_ptr<ASTNode> node);

    std::string genTerm(std::shared_ptr<ASTNode> node);

    std::string genFactor(std::shared_ptr<ASTNode> node);

    std::string genComparisonExpr(std::shared_ptr<ASTNode> node);



    // === 函数调用 ===

    std::string genCallExpression(std::shared_ptr<ASTNode> node);



    // === 控制流 ===

    void genIfStatement(std::shared_ptr<ASTNode> node);

    void genWhileStatement(std::shared_ptr<ASTNode> node);

    void genForStatement(std::shared_ptr<ASTNode> node);

    void genLoopStatement(std::shared_ptr<ASTNode> node);

    void genBreakStatement(std::shared_ptr<ASTNode> node);

    void genContinueStatement(std::shared_ptr<ASTNode> node);

    void genReturnStatement(std::shared_ptr<ASTNode> node);



    // === 数组 ===

    std::string genArrayExpression(std::shared_ptr<ASTNode> node);



    // === 类型 ===

    VarType parseTypeFromNode(std::shared_ptr<ASTNode> typeNode);

};



#endif

