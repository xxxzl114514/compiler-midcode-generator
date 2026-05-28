#pragma once



#ifndef PARSER_H



#define PARSER_H







#include <iostream>



#include <string>



#include <vector>



#include <memory>



#include "lexer.h"







enum class ASTNodeType {



    // 基础节点



    PROGRAM,              // 整个程序的根节点，包含所有顶层Decl



    DECLARATION_LIST,     // DeclList，包含多个Decl（Func、Var等）



    DECLARATION,          // 通用Decl节点（可能是Func或Var）



    FUNCTION_DECLARATION, // FuncDecl节点，包含Func名、参数、返回值、Func体



    FUNCTION_HEAD,        // Func头部，包含Func签名（名、参数、返回值Type）



    PARAM_LIST,           // 参数列表，如 (a: i32, b: i32)



    PARAM,                // 单个参数，如 a: i32



    STATEMENT_BLOCK,      // StmtBlock，用 {} 包围的代码块



    STATEMENT,            // 通用Stmt节点（if、while、赋值等）







    // Var相关



    VARIABLE_DECLARATION,         // VarDecl，如 let x: i32



    VARIABLE_DECLARATION_STATEMENT, // 作为Stmt的VarDecl



    ASSIGNMENT_STATEMENT,         // 赋值Stmt，如 x = 5



    VAR_DECL_ASSIGN_STATEMENT,    // Decl并赋值，如 let x = 5







    // Expr



    EXPRESSION,           // 通用Expr节点



    ADDITIVE_EXPRESSION,  // 加法Expr，如 a + b - c



    TERM,                 // 乘法Expr，如 a * b / c



    FACTOR,               // Expr中的Factor（最基本的Expr单元）



    IDENTIFIER_EXPR,      // IdentExpr，如Var名 x



    NUMBER_EXPR,         // 数字Expr，如 42



    CALL_EXPRESSION,     // Func调用Expr，如 foo(1, 2)



    ARG_LIST,           // 参数列表，Func调用的ArgList



    ARRAY_EXPRESSION,   // ArrayExpr，如 [1, 2, 3]







    // 控制流



    IF_STATEMENT,       // if Stmt，如 if (x > 0) { ... }



    ELSE_PART,     // else 部分，if Stmt的可选 else 分支



    WHILE_STATEMENT,   // while 循环，如 while (x < 10) { ... }



    FOR_STATEMENT,    // for 循环，如 for i in 0..10 { ... }



    LOOP_STATEMENT,    // 无限循环，如 loop { ... }



    BREAK_STATEMENT,  // break Stmt，跳出循环



    CONTINUE_STATEMENT, // continue Stmt，继续下一次循环



    RETURN_STATEMENT,   // return Stmt，从Func返回







    // 比较运算



    COMPARISON_EXPR,    // 比较Expr，如 x > y



    COMPARISON_OP,    // CompOpNode（>、<、==等）







    // Type和LValue



    TYPE_SPECIFIER,     // Type说明符，如 i32, bool



    VARIABLE_ATTRIBUTE, // Var属性（如 mut 可变性）



    LVALUE,   // LValueExpr（可以出现在赋值左侧的Expr）



    REFERENCE_EXPR,    // 引用Expr，如 &x







    // Keyword



    KEYWORD_I32,



    KEYWORD_FN,



    KEYWORD_IF,



    KEYWORD_ELSE,



    KEYWORD_WHILE,



    KEYWORD_RETURN,



    KEYWORD_LET,



    KEYWORD_MUT,



    KEYWORD_FOR,



    KEYWORD_IN,



    KEYWORD_LOOP,



    KEYWORD_BREAK,



    KEYWORD_CONTINUE,







    // Operator



    OP_ASSIGN,



    OP_PLUS,



    OP_MINUS,



    OP_MULT,



    DEREF,            // 解引用 *



    OP_DIV,



    OP_EQ,



    OP_GT,



    OP_GE,



    OP_LT,



    OP_LE,



    OP_NE,



    OP_AND,







    // Delim



    LPAREN,        // 左括号 (



    RPAREN,       // 右括号 )



    LBRACE,      // 左花括号 {



    RBRACE,     // 右花括号 }



    LBRACKET,    // 左方括号 [



    RBRACKET,   // 右方括号 ]



    SEMICOLON,  // 分号 ;



    COLON, // 冒号 :



    COMMA,// 逗号 ,



    ARROW,      // 箭头 ->



    DOT,     // 点 .



    DOTDOT,    // RangeOperator ..







    // 其他



    EMPTY,



    IDENTIFIER,



    ERROR_IDENTIFIER,



    NUMBER,



    UNKNOWN,



    ERROR



};







struct ASTNode {



    ASTNodeType type;



    std::string value;



    std::vector<std::shared_ptr<ASTNode>> children;







    ASTNode(ASTNodeType t, const std::string& v = "") : type(t), value(v) {}







    void addChild(std::shared_ptr<ASTNode> child) {



        children.push_back(child);



    }



};







class Parser {



private:



    std::vector<Token> tokens;



    size_t pos;



    int parseLevel;







    void error(const std::string& message);



    Token& currentToken();



    Token& peek(int offset);



    void consume(TokenType expectedType);



    bool match(TokenType type);







    // 基础程序结构 (1.1)



    std::shared_ptr<ASTNode> parseProgram();



    std::shared_ptr<ASTNode> parseDeclarationList();



    std::shared_ptr<ASTNode> parseFunctionDeclaration();



    std::shared_ptr<ASTNode> parseFunctionHead();



    std::shared_ptr<ASTNode> parseStatementBlock();







    // Stmt (1.2, 1.3)



    std::shared_ptr<ASTNode> parseStatement();



    std::shared_ptr<ASTNode> parseReturnStatement();







    // Func输入输出 (1.4, 1.5)



    std::shared_ptr<ASTNode> parseParamList();



    std::shared_ptr<ASTNode> parseParam();



    std::shared_ptr<ASTNode> parseReturnType();







    // VarDecl (2.0, 2.1, 2.2, 2.3)



    std::shared_ptr<ASTNode> parseVariableDeclaration();



    std::shared_ptr<ASTNode> parseVariableDeclarationStatement();



    std::shared_ptr<ASTNode> parseAssignmentStatement();







    // Expr (3.1-3.5)



    std::shared_ptr<ASTNode> parseExpression();



    std::shared_ptr<ASTNode> parseAdditiveExpression();



    std::shared_ptr<ASTNode> parseTerm();



    std::shared_ptr<ASTNode> parseFactor();



    std::shared_ptr<ASTNode> parseArgList();







    // 选择结构 (4.1-4.3)



    std::shared_ptr<ASTNode> parseIfStatement();



    std::shared_ptr<ASTNode> parseElsePart();







    // 循环结构 (5.0-5.4)



    std::shared_ptr<ASTNode> parseLoopStatement();



    std::shared_ptr<ASTNode> parseWhileStatement();



    std::shared_ptr<ASTNode> parseForStatement();



    std::shared_ptr<ASTNode> parseLoop();



    std::shared_ptr<ASTNode> parseBreakContinue();







    // Type和LValue (0.1-0.3)



    std::shared_ptr<ASTNode> parseType();



    std::shared_ptr<ASTNode> parseVariableAttribute();



    std::shared_ptr<ASTNode> parseLValue();







    // CompOp



    std::shared_ptr<ASTNode> parseComparisonOp();







public:



    Parser(const std::vector<Token>& t);



    std::shared_ptr<ASTNode> parse();



    std::string getTypeName(ASTNodeType type);



    void printAST(std::shared_ptr<ASTNode> node);



    void printAST(std::shared_ptr<ASTNode> node, const std::string& prefix, bool isLast);



};







#endif



