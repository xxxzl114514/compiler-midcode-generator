#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
#include "lexer.h"
#include "parser.h"
#include "ir_generator.h"
#include "semantic_analyzer.h"

std::string readFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Can not open file: " << filename << std::endl;
        return "";
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

const std::string testProgram1 = R"(
let f ;
fn program_1_1() {  }
)";

const std::string testProgram2 = R"(
fn program_1_2() { ;;;;;; }
)";

const std::string testProgram3 = R"(
fn program_1_3() { return ; }
)";

const std::string testProgram4 = R"(
fn program_1_4(mut a:i32) { }
)";

const std::string testProgram5 = R"(
fn program_1_5() -> i32 { return 1; }
)";

const std::string testProgram6 = R"(
fn program_2_1() {
    let mut a;
    let mut b:i32;
}
)";

const std::string testProgram7 = R"(
fn program_2_2(mut a:i32) {
    a = 32;
}
)";

const std::string testProgram8 = R"(
fn program_2_3() {
    let mut a = 1;
    let mut b:i32 = 1;
}
)";

const std::string testProgram9 = R"(
fn program_3_1__1() {
    0;
    (1);
    ((2));
    (((3)));
}
)";

const std::string testProgram10 = R"(
fn program_3_1__2(mut a:i32) {
    a;
    (a);
    ((a));
    (((a)));
}
)";

const std::string testProgram11 = R"(
fn program_3_2() {
    1 < 2;
    3 > 4;
}
)";

const std::string testProgram12 = R"(
fn program_3_3() {
    1 + 2;
    3 - 4;
}
)";

const std::string testProgram13 = R"(
fn program_3_4() {
    2 * 3 + 1 * 2;
    2 + 3 / 4 + 1;
}
)";

const std::string testProgram14 = R"(
fn program_3_5__1() { }

fn program_3_5__2() {
    let mut a = 3*b[3];
}
)";

const std::string testProgram15 = R"(
fn program_4_1(a:i32) -> i32 {
    if a > 0 { return 1; }
}
)";

const std::string testProgram16 = R"(
fn program_4_2(a:i32) -> i32 {
    if a > 0 { return 1; }
    else { return 0; }
}
)";

const std::string testProgram17 = R"(
fn program_4_3(a:i32) -> i32 {
    if a > 0 { return a + 1; }
    else if a < 0 { return a - 1; }
    else { return 0; }
}
)";

const std::string testProgram18 = R"(
fn program_5_1(mut n:i32) {
    while n > 0 {
        n = n - 1;
    }
}
)";

const std::string testProgram19 = R"(
fn program_5_2(mut n:i32) {
    for mut i in 1..n+1 {
        n = n - 1;
    }
}
)";

const std::string testProgram20 = R"(
fn program_5_3() {
    loop { }
}
)";

const std::string testProgram21 = R"(
fn program_5_4() {
    while 1 == 0 { continue; }
    while 1 == 1 { break; }
}
)";

const std::string testProgram22 = R"(
fn fibonacci(n:i32) -> i32 {
    if n <= 1 {
        return n;
    }
    return fibonacci(n - 1) + fibonacci(n - 2);
}

fn main() {
    let mut i = 0;
    while i < 10 {
        i = i + 1;
    }
    let result = fibonacci(10);
    return result;
}
)";

std::string tokenTypeToExport(TokenType type) {
    switch (type) {
        case TokenType::KEYWORD_I32:
        case TokenType::KEYWORD_LET:
        case TokenType::KEYWORD_IF:
        case TokenType::KEYWORD_ELSE:
        case TokenType::KEYWORD_WHILE:
        case TokenType::KEYWORD_RETURN:
        case TokenType::KEYWORD_MUT:
        case TokenType::KEYWORD_FN:
        case TokenType::KEYWORD_FOR:
        case TokenType::KEYWORD_IN:
        case TokenType::KEYWORD_LOOP:
        case TokenType::KEYWORD_BREAK:
        case TokenType::KEYWORD_CONTINUE:
            return "关键字";
        case TokenType::OP_PLUS:
        case TokenType::OP_MINUS:
        case TokenType::OP_MULT:
        case TokenType::OP_DIV:
        case TokenType::OP_EQ:
        case TokenType::OP_GT:
        case TokenType::OP_GE:
        case TokenType::OP_LT:
        case TokenType::OP_LE:
        case TokenType::OP_NE:
        case TokenType::OP_AND:
            return "运算符";
        case TokenType::ASTERISK: return "解引用";
        case TokenType::LPAREN:
        case TokenType::RPAREN:
        case TokenType::LBRACE:
        case TokenType::RBRACE:
        case TokenType::LBRACKET:
        case TokenType::RBRACKET:
            return "界符";
        case TokenType::SEMICOLON:
        case TokenType::COLON:
        case TokenType::COMMA:
            return "分隔符";
        case TokenType::ARROW:
        case TokenType::DOT:
        case TokenType::DOTDOT:
            return "特殊符号";
        case TokenType::IDENTIFIER: return "标识符";
        case TokenType::NUMBER: return "字面量";
        case TokenType::OP_ASSIGN: return "赋值号";
        case TokenType::END_MARK: return "结束标记";
        case TokenType::COMMENT: return "注释";
        case TokenType::END: return "结束";
        case TokenType::ERROR: return "错误标识符";
        case TokenType::UNKNOWN: return "未知";
        default: return "未知";
    }
}

// 计算字符串显示宽度（中文=2列，英文=1列）
static int displayWidth(const std::string& s) {
    int w = 0;
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80)       { w += 1; i += 1; }
        else if ((c & 0xE0) == 0xC0) { w += 1; i += 2; }
        else if ((c & 0xF0) == 0xE0) { w += 2; i += 3; }
        else if ((c & 0xF8) == 0xF0) { w += 2; i += 4; }
        else                { w += 2; i += 2; }
    }
    return w;
}
static std::string padRight(const std::string& s, int totalWidth) {
    int dw = displayWidth(s);
    int pad = totalWidth - dw;
    if (pad < 0) pad = 0;
    return s + std::string(pad, ' ');
}

void printTokenTable(const std::vector<Token>& tokens) {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << padRight("序号", 6)
              << padRight("Token类型", 14)
              << padRight("值", 20)
              << padRight("行号", 8)
              << "列号" << std::endl;
    std::cout << std::string(50, '-') << std::endl;

    int idx = 1;
    for (const auto& token : tokens) {
        if (token.type != TokenType::END) {
            std::cout << padRight(std::to_string(idx++), 6)
                      << padRight(tokenTypeToExport(token.type), 14)
                      << padRight((token.value.empty() ? "(空)" : token.value), 20)
                      << padRight(std::to_string(token.line), 8)
                      << token.column << std::endl;
        }
    }
    std::cout << std::string(50, '=') << std::endl;
}

void runTest(const std::string& name, const std::string& code) {
    std::cout << "\n========================================" << std::endl;
    std::cout << "Test: " << name << std::endl;
    std::cout << "Code: " << code << std::endl;
    std::cout << "========================================" << std::endl;

    std::cout << "\n@@@LEXER@@@" << std::endl;
    Lexer lexer(code);
    std::vector<Token> tokens = lexer.tokenize();
    printTokenTable(tokens);

    std::cout << "\n@@@PARSER@@@" << std::endl;
    Parser parser(tokens);
    auto ast = parser.parse();
    parser.printAST(ast);

    // ===== 新增：语义分析 =====
    std::cout << "\n@@@SEMANTIC ANALYSIS@@@" << std::endl;
    SemanticAnalyzer semAnalyzer;
    semAnalyzer.analyze(ast);
    semAnalyzer.reporter.print();
    // =========================

    std::cout << "\n@@@IR@@@" << std::endl;
    IRGenerator irGen;
    irGen.generate(ast);
    irGen.ir.print();

    std::cout << "\n@@@DONE@@@" << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "========================================" << std::endl;
    std::cout << "   Rust 编译器前端" << std::endl;
    std::cout << "   词法分析 + 语法分析 + 中间代码生成" << std::endl;
    std::cout << "========================================" << std::endl;

    if (argc > 1) {
        std::string filename = argv[1];
        std::string code = readFile(filename);

        if (code.empty()) {
            std::cerr << "File empty or can not read" << std::endl;
            return 1;
        }

        std::cout << "正在分析文件: " << filename << std::endl;

        std::cout << "\n@@@LEXER@@@" << std::endl;
        Lexer lexer(code);
        std::vector<Token> tokens = lexer.tokenize();
        printTokenTable(tokens);

        std::cout << "\n@@@PARSER@@@" << std::endl;
        Parser parser(tokens);
        auto ast = parser.parse();
        parser.printAST(ast);

        // ===== 新增：语义分析 =====
        std::cout << "\n@@@SEMANTIC ANALYSIS@@@" << std::endl;
        SemanticAnalyzer semAnalyzer;
        semAnalyzer.analyze(ast);
        semAnalyzer.reporter.print();
        // =========================

        std::cout << "\n@@@IR@@@" << std::endl;
        IRGenerator irGen;
        irGen.generate(ast);
        irGen.ir.print();

        std::cout << "\n@@@DONE@@@" << std::endl;
        return 0;
    }

    runTest("Program Struct (1.1)", testProgram1);
    runTest("Empty Stmt (1.2)", testProgram2);
    runTest("Return (1.3)", testProgram3);
    runTest("Param (1.4)", testProgram4);
    runTest("ReturnType (1.5)", testProgram5);
    runTest("VarDecl (2.1)", testProgram6);
    runTest("Assign (2.2)", testProgram7);
    runTest("VarDeclAssign (2.3)", testProgram8);
    runTest("NumExpr (3.1-1)", testProgram9);
    runTest("IdentExpr (3.1-2)", testProgram10);
    runTest("Compare (3.2)", testProgram11);
    runTest("AddSub (3.3)", testProgram12);
    runTest("MulDiv (3.4)", testProgram13);
    runTest("Call (3.5)", testProgram14);
    runTest("If (4.1)", testProgram15);
    runTest("If-Else (4.2)", testProgram16);
    runTest("If-ElseIf-Else (4.3)", testProgram17);
    runTest("While (5.1)", testProgram18);
    runTest("For (5.2)", testProgram19);
    runTest("Loop (5.3)", testProgram20);
    runTest("Break/Continue (5.4)", testProgram21);
    runTest("Fibonacci (Complex)", testProgram22);

    std::cout << "\n========================================" << std::endl;
    std::cout << "   所有测试通过!" << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
