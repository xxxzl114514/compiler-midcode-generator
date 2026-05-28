#include "parser.h"

Parser::Parser(const std::vector<Token>& t) : tokens(t), pos(0), parseLevel(0) {}

void Parser::error(const std::string& message) {

    Token& tok = currentToken();

    std::clog << "Syntax error at line " << tok.line << ", column " << tok.column

        << ": " << message << std::endl;

    std::clog << "  current token: (" << tok.value << ")" << std::endl;

}

Token& Parser::currentToken() {

    if (pos < tokens.size()) {

        return tokens[pos];

    }

    return tokens.back();

}

Token& Parser::peek(int offset) {

    size_t peekPos = pos + offset;

    if (peekPos < tokens.size()) {

        return tokens[peekPos];

    }

    return tokens.back();

}

void Parser::consume(TokenType expectedType) {

    if (currentToken().type == expectedType) {

        pos++;

    }

    else {

        error("Expected token type: " + tokenTypeToString(expectedType) +

            ", actual: " + tokenTypeToString(currentToken().type));

        // 推进pos以避免无限循环

        pos++;

    }

}

bool Parser::match(TokenType type) {

    return currentToken().type == type;

}

static int fn_idx = 0;

static int var_idx = 0;

// ========================================

// 基础程序结构 (1.1)

// ========================================

std::shared_ptr<ASTNode> Parser::parseProgram() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::PROGRAM, "Program");

    fn_idx = 0;

    var_idx = 0;

    while (currentToken().type != TokenType::END) {

        node->addChild(parseDeclarationList());

    }

    return node;

}

// 目前只能解析FuncDecl和VarDecl

std::shared_ptr<ASTNode> Parser::parseDeclarationList() {

    if (currentToken().type == TokenType::KEYWORD_FN){

        return parseFunctionDeclaration();

    }

    else if (currentToken().type == TokenType::KEYWORD_LET) {

        return parseVariableDeclarationStatement();

    }

    error("DeclType");

    consume(currentToken().type);

    return std::make_shared<ASTNode>(ASTNodeType::UNKNOWN, "Unknown declaration");

}

std::shared_ptr<ASTNode> Parser::parseFunctionDeclaration() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::FUNCTION_DECLARATION, "Func" + std::to_string(++fn_idx));

    // Func头

    node->addChild(parseFunctionHead());

    // Func体

    node->addChild(parseStatementBlock());

    return node;

}

std::shared_ptr<ASTNode> Parser::parseFunctionHead() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::FUNCTION_HEAD, getTypeName(ASTNodeType::FUNCTION_HEAD));

    // fn

    consume(TokenType::KEYWORD_FN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_FN, "fn"));

    // Func名

    if (currentToken().type == TokenType::IDENTIFIER) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER, currentToken().value));

        consume(TokenType::IDENTIFIER);

    }

    else if (currentToken().type == TokenType::ERROR) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, currentToken().value));

        consume(TokenType::ERROR);

    }

    // (

    consume(TokenType::LPAREN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::LPAREN, "("));

    // 参数列表

    if (currentToken().type != TokenType::RPAREN) {

        node->addChild(parseParamList());

    }

    // )

    consume(TokenType::RPAREN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::RPAREN, ")"));

    // 返回Type ->

    if (currentToken().type == TokenType::ARROW) {

        consume(TokenType::ARROW);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::ARROW, "->"));

        node->addChild(parseType());

    }

    return node;

}

// Rust中的StmtBlock和块Expr存在区别，但在此处不做区分

std::shared_ptr<ASTNode> Parser::parseStatementBlock() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::STATEMENT_BLOCK, getTypeName(ASTNodeType::STATEMENT_BLOCK));

    consume(TokenType::LBRACE);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACE, "{"));

    // 解析块中的Stmt列表

    while (currentToken().type != TokenType::RBRACE &&

        currentToken().type != TokenType::END) {

        node->addChild(parseStatement());

    }

    if (node->children.back()->type == ASTNodeType::LBRACE)

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::EMPTY, "<empty>"));

    consume(TokenType::RBRACE);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACE, "}"));

    return node;

}

// ========================================

// Stmt (1.2, 1.3)

// ========================================

std::shared_ptr<ASTNode> Parser::parseStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::STATEMENT, getTypeName(ASTNodeType::STATEMENT));

    std::string temp = currentToken().value;    // 专门为了保存错误Ident的值

    switch (currentToken().type) {

        case TokenType::SEMICOLON:

            // 空Stmt

            consume(TokenType::SEMICOLON);

            return std::make_shared<ASTNode>(ASTNodeType::EMPTY, ";");

        case TokenType::KEYWORD_RETURN:

            return parseReturnStatement();

        case TokenType::KEYWORD_LET:

            return parseVariableDeclarationStatement();

        case TokenType::KEYWORD_IF:

            return parseIfStatement();

        case TokenType::KEYWORD_WHILE:

            return parseWhileStatement();

        case TokenType::KEYWORD_FOR:

            return parseForStatement();

        case TokenType::KEYWORD_LOOP:

            return parseLoop();

        case TokenType::KEYWORD_BREAK:

        case TokenType::KEYWORD_CONTINUE:

            return parseBreakContinue();

        case TokenType::IDENTIFIER:

            // 可能是赋值Stmt或ExprStmt

            // 检查 =, [ (Array下标赋值), . (TupElem赋值)

            if (peek(1).type == TokenType::OP_ASSIGN ||

                peek(1).type == TokenType::LBRACKET ||

                peek(1).type == TokenType::DOT) {

                return parseAssignmentStatement();

            }

            // 否则作为ExprStmt处理

            node->addChild(parseExpression());

            // 如果当前token是RBRACE，说明这是块Expr中的最后一条Stmt，不需要分号

            if (currentToken().type != TokenType::RBRACE) {

                consume(TokenType::SEMICOLON);

            }

            return node;

        case TokenType::ERROR:

            consume(TokenType::ERROR);

            return std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, temp);

        case TokenType::LBRACE:

            // 块Expr作为Stmt

            return parseStatementBlock();

        case TokenType::ASTERISK:

            // 解引用赋值Stmt，如 *ptr = value;

            return parseAssignmentStatement();

        default:

            // ExprStmt

            if (currentToken().type != TokenType::RBRACE) {

                node->addChild(parseExpression());

                // 如果当前token是RBRACE，说明这是块Expr中的最后一条Stmt，不需要分号

                if (currentToken().type != TokenType::RBRACE) {

                    consume(TokenType::SEMICOLON);

                }

                return node;

            }

            return std::make_shared<ASTNode>(ASTNodeType::EMPTY, "");

    }

}

std::shared_ptr<ASTNode> Parser::parseReturnStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::RETURN_STATEMENT, getTypeName(ASTNodeType::RETURN_STATEMENT));

    consume(TokenType::KEYWORD_RETURN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_RETURN, "return"));

    // 检查是否有返回值

    if (currentToken().type != TokenType::SEMICOLON) {

        node->addChild(parseExpression());

    }

    consume(TokenType::SEMICOLON);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::SEMICOLON, ";"));

    return node;

}

// ========================================

// Func输入输出 (1.4, 1.5)

// ========================================

std::shared_ptr<ASTNode> Parser::parseParamList() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::PARAM_LIST, getTypeName(ASTNodeType::PARAM_LIST));

    node->addChild(parseParam());

    while (currentToken().type == TokenType::COMMA) {

        consume(TokenType::COMMA);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::COMMA, ","));

        node->addChild(parseParam());

    }

    return node;

}

std::shared_ptr<ASTNode> Parser::parseParam() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::PARAM, getTypeName(ASTNodeType::PARAM));

    // Var属性 (可选的 mut)

    node->addChild(parseVariableAttribute());

    // Ident

    if (currentToken().type == TokenType::IDENTIFIER) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER, currentToken().value));

        consume(TokenType::IDENTIFIER);

    }

    else if (currentToken().type == TokenType::ERROR) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, currentToken().value));

        consume(TokenType::ERROR);

    }

    // :

    consume(TokenType::COLON);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::COLON, ":"));

    // Type

    auto param_type = parseType();

    node->addChild(param_type);

    node->value = "<" + param_type->value + ">";

    return node;

}

std::shared_ptr<ASTNode> Parser::parseReturnType() {

    return parseType();

}

// ========================================

// VarDecl (2.0, 2.1, 2.2, 2.3)

// ========================================

std::shared_ptr<ASTNode> Parser::parseVariableDeclaration() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::VARIABLE_DECLARATION, "Var" + std::to_string(++var_idx));

    // Var属性

    node->addChild(parseVariableAttribute());

    // Ident

    if (currentToken().type == TokenType::IDENTIFIER) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER, currentToken().value));

        consume(TokenType::IDENTIFIER);

    }

    else if (currentToken().type == TokenType::ERROR) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, currentToken().value));

        consume(TokenType::ERROR);

    }

    // : Type (可选)

    if (currentToken().type == TokenType::COLON) {

        consume(TokenType::COLON);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::COLON, ":"));

        node->addChild(parseType());

    }

    return node;

}

std::shared_ptr<ASTNode> Parser::parseVariableDeclarationStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::VARIABLE_DECLARATION_STATEMENT,

        getTypeName(ASTNodeType::VARIABLE_DECLARATION_STATEMENT));

    consume(TokenType::KEYWORD_LET);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_LET, "let"));

    // 先解析VarDecl

    node->addChild(parseVariableDeclaration());

    // 检查是否有 = 赋值

    if (currentToken().type == TokenType::OP_ASSIGN) {

        // VarDecl并赋值: let mut a = expr;

        consume(TokenType::OP_ASSIGN);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_ASSIGN, "="));

        node->addChild(parseExpression());

    }

    consume(TokenType::SEMICOLON);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::SEMICOLON, ";"));

    return node;

}

std::shared_ptr<ASTNode> Parser::parseAssignmentStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::ASSIGNMENT_STATEMENT, 

        getTypeName(ASTNodeType::ASSIGNMENT_STATEMENT));

    // LValue

    node->addChild(parseLValue());

    // =

    consume(TokenType::OP_ASSIGN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_ASSIGN, "="));

    // Expr

    node->addChild(parseExpression());

    // ;

    consume(TokenType::SEMICOLON);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::SEMICOLON, ";"));

    return node;

}

// ========================================

// Expr (3.1-3.5)

// ========================================

std::shared_ptr<ASTNode> Parser::parseExpression() {

    // 解析比较Expr (3.2)

    auto left = parseAdditiveExpression();

    while (currentToken().type == TokenType::OP_EQ ||

        currentToken().type == TokenType::OP_NE ||

        currentToken().type == TokenType::OP_GT ||

        currentToken().type == TokenType::OP_GE ||

        currentToken().type == TokenType::OP_LT ||

        currentToken().type == TokenType::OP_LE) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::COMPARISON_EXPR, getTypeName(ASTNodeType::COMPARISON_EXPR));

        node->addChild(left);

        node->addChild(parseComparisonOp());

        node->addChild(parseAdditiveExpression());

        left = node;

    }

    return left;

}

std::shared_ptr<ASTNode> Parser::parseAdditiveExpression() {

    // 解析加减Expr (3.3)

    auto left = parseTerm();

    while (currentToken().type == TokenType::OP_PLUS ||

        currentToken().type == TokenType::OP_MINUS) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::ADDITIVE_EXPRESSION, 

            getTypeName(ASTNodeType::ADDITIVE_EXPRESSION));

        node->addChild(left);

        if (currentToken().type == TokenType::OP_PLUS) {

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_PLUS, "+"));

            consume(TokenType::OP_PLUS);

        }

        else {

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_MINUS, "-"));

            consume(TokenType::OP_MINUS);

        }

        node->addChild(parseTerm());

        left = node;

    }

    return left;

}

std::shared_ptr<ASTNode> Parser::parseTerm() {

    // 解析乘除和按位与Expr (3.4)

    auto left = parseFactor();

    while (currentToken().type == TokenType::OP_MULT ||

        currentToken().type == TokenType::OP_DIV ||

        currentToken().type == TokenType::OP_AND) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::TERM, getTypeName(ASTNodeType::TERM));

        node->addChild(left);

        if (currentToken().type == TokenType::OP_MULT) {

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_MULT, "*"));

            consume(TokenType::OP_MULT);

        }

        else if (currentToken().type == TokenType::OP_DIV) {

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_DIV, "/"));

            consume(TokenType::OP_DIV);

        }

        else {

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_AND, "&"));

            consume(TokenType::OP_AND);

        }

        node->addChild(parseFactor());

        left = node;

    }

    return left;

}

std::shared_ptr<ASTNode> Parser::parseFactor() {

    // 基本Expr (3.1) 和Func调用 (3.5)

    // 解引用Expr *expr

    if (currentToken().type == TokenType::ASTERISK) {

        if (peek(1).type == TokenType::NUMBER)

            error("");

        auto node = std::make_shared<ASTNode>(ASTNodeType::DEREF, getTypeName(ASTNodeType::DEREF));

        consume(TokenType::ASTERISK);

        node->addChild(parseFactor());

        return node;

    }

    // 引用Expr &expr 或 &mut expr

    if (currentToken().type == TokenType::OP_AND) {

        if (peek(1).type == TokenType::NUMBER)

            error("");

        auto node = std::make_shared<ASTNode>(ASTNodeType::REFERENCE_EXPR, getTypeName(ASTNodeType::REFERENCE_EXPR));

        consume(TokenType::OP_AND);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_AND, "&"));

        // 检查是否有 mut

        if (currentToken().type == TokenType::KEYWORD_MUT) {

            consume(TokenType::KEYWORD_MUT);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_MUT, "mut"));

        }

        node->addChild(parseFactor());

        return node;

    }

    // 数字

    if (currentToken().type == TokenType::NUMBER) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::NUMBER_EXPR, currentToken().value);

        consume(TokenType::NUMBER);

        return node;

    }

    // Ident (可能是Var或Func调用)

    if (currentToken().type == TokenType::IDENTIFIER || currentToken().type == TokenType::ERROR) {

        // 检查是否是Func调用

        if (peek(1).type == TokenType::LPAREN) {

            auto node = std::make_shared<ASTNode>(ASTNodeType::CALL_EXPRESSION, currentToken().value);

            if (currentToken().type == TokenType::IDENTIFIER) {

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER, currentToken().value));

                consume(TokenType::IDENTIFIER);

            }

            else {

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, currentToken().value));

                consume(TokenType::ERROR);

            }

            consume(TokenType::LPAREN);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::LPAREN, "("));

            if (currentToken().type != TokenType::RPAREN) {

                node->addChild(parseArgList());

            }

            consume(TokenType::RPAREN);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::RPAREN, ")"));

            return node;

        }

        else {

            // IdentExpr（可能带有Array下标或TupElem访问）

            auto node = std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER_EXPR, currentToken().value);

            consume(TokenType::IDENTIFIER);

            // 检查Array下标访问

            while (currentToken().type == TokenType::LBRACKET) {

                auto subscriptNode = std::make_shared<ASTNode>(ASTNodeType::FACTOR, "ArrElem");

                subscriptNode->addChild(node);

                consume(TokenType::LBRACKET);

                subscriptNode->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACKET, "["));

                subscriptNode->addChild(parseExpression());

                consume(TokenType::RBRACKET);

                subscriptNode->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACKET, "]"));

                node = subscriptNode;

            }

            // 检查TupElem访问

            while (currentToken().type == TokenType::DOT) {

                auto fieldNode = std::make_shared<ASTNode>(ASTNodeType::FACTOR, "TupElem");

                fieldNode->addChild(node);

                consume(TokenType::DOT);

                fieldNode->addChild(std::make_shared<ASTNode>(ASTNodeType::DOT, "."));

                if (currentToken().type == TokenType::NUMBER) {

                    fieldNode->addChild(std::make_shared<ASTNode>(ASTNodeType::NUMBER, currentToken().value));

                    consume(TokenType::NUMBER);

                }

                else if (currentToken().type == TokenType::IDENTIFIER) {

                    fieldNode->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER, currentToken().value));

                    consume(TokenType::IDENTIFIER);

                }

                else if (currentToken().type == TokenType::ERROR) {

                    fieldNode->addChild(std::make_shared<ASTNode>(ASTNodeType::ERROR_IDENTIFIER, currentToken().value));

                    consume(TokenType::ERROR);

                }

                else

                error("Missing tuple field index");

                node = fieldNode;

            }

            return node;

        }

    }

    // 块Expr { statement; ... }

    if (currentToken().type == TokenType::LBRACE) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::STATEMENT_BLOCK, getTypeName(ASTNodeType::STATEMENT_BLOCK));

        consume(TokenType::LBRACE);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACE, "{"));

        // 解析块中的Stmt列表

        while (currentToken().type != TokenType::RBRACE &&

            currentToken().type != TokenType::END) {

            node->addChild(parseStatement());

        }

        consume(TokenType::RBRACE);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACE, "}"));

        return node;

    }

    // ifExpr (用作赋值右侧的值，如: let x = if cond { 1 } else { 0 };)

    if (currentToken().type == TokenType::KEYWORD_IF) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::IF_STATEMENT, getTypeName(ASTNodeType::IF_STATEMENT));

        consume(TokenType::KEYWORD_IF);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_IF, "if"));

        // 条件Expr

        node->addChild(parseExpression());

        // if后的Expr块

        if (currentToken().type == TokenType::LBRACE) {

            node->addChild(parseStatementBlock());

        }

        else {

            node->addChild(parseExpression());

        }

        // else部分

        if (currentToken().type == TokenType::KEYWORD_ELSE) {

            consume(TokenType::KEYWORD_ELSE);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_ELSE, "else"));

            // 检查是否是else if

            if (currentToken().type == TokenType::KEYWORD_IF) {

                // 递归解析else if

                node->addChild(parseFactor()); // 复用parseFactor来解析else ifExpr

            }

            else if (currentToken().type == TokenType::LBRACE) {

                node->addChild(parseStatementBlock());

            }

            else {

                node->addChild(parseExpression());

            }

        }

        return node;

    }

    // loopExpr (用作赋值右侧的值，如: let x = loop { break 2; };)

    if (currentToken().type == TokenType::KEYWORD_LOOP) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::LOOP_STATEMENT, getTypeName(ASTNodeType::LOOP_STATEMENT));

        consume(TokenType::KEYWORD_LOOP);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_LOOP, "loop"));

        // loop后的Expr块

        node->addChild(parseStatementBlock());

        return node;

    }

    // Array字面量 [expr, expr, ...]

    if (currentToken().type == TokenType::LBRACKET) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::ARRAY_EXPRESSION, 

            getTypeName(ASTNodeType::ARRAY_EXPRESSION));

        consume(TokenType::LBRACKET);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACKET, "["));

        if (currentToken().type != TokenType::RBRACKET) {

            node->addChild(parseExpression());

            while (currentToken().type == TokenType::COMMA) {

                consume(TokenType::COMMA);

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::COMMA, ","));

                node->addChild(parseExpression());

            }

        }

        consume(TokenType::RBRACKET);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACKET, "]"));

        return node;

    }

    // ( Expr ) 或 TupleExpr (expr1, expr2, ...)

    if (currentToken().type == TokenType::LPAREN) {

        consume(TokenType::LPAREN);

        // 检查是否是空Tuple ()

        if (currentToken().type == TokenType::RPAREN) {

            consume(TokenType::RPAREN);

            return std::make_shared<ASTNode>(ASTNodeType::EMPTY, "()");

        }

        // 解析第一个Expr

        auto node = parseExpression();

        // 检查是否有逗号（表示TupleExpr）

        if (currentToken().type == TokenType::COMMA) {

            auto tupleNode = std::make_shared<ASTNode>(ASTNodeType::FACTOR, "Tuple");

            tupleNode->addChild(node);

            while (currentToken().type == TokenType::COMMA) {

                consume(TokenType::COMMA);

                tupleNode->addChild(std::make_shared<ASTNode>(ASTNodeType::COMMA, ","));

                tupleNode->addChild(parseExpression());

            }

            consume(TokenType::RPAREN);

            tupleNode->addChild(std::make_shared<ASTNode>(ASTNodeType::RPAREN, ")"));

            return tupleNode;

        }

        // 单个Expr

        else {

            consume(TokenType::RPAREN);

            auto parenNode = std::make_shared<ASTNode>(ASTNodeType::FACTOR, "ParenExpr");

            parenNode->addChild(std::make_shared<ASTNode>(ASTNodeType::LPAREN, "("));

            parenNode->addChild(node);

            parenNode->addChild(std::make_shared<ASTNode>(ASTNodeType::RPAREN, ")"));

            return parenNode;

        }

        return node;

    }

    // 错误处理

    error("Cannot parse factor");

    return std::make_shared<ASTNode>(ASTNodeType::ERROR, getTypeName(ASTNodeType::ERROR));

}

std::shared_ptr<ASTNode> Parser::parseArgList() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::ARG_LIST, getTypeName(ASTNodeType::ARG_LIST));

    node->addChild(parseExpression());

    while (currentToken().type == TokenType::COMMA) {

        consume(TokenType::COMMA);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::COMMA, ","));

        node->addChild(parseExpression());

    }

    return node;

}

// ========================================

// 选择结构 (4.1-4.3)

// ========================================

std::shared_ptr<ASTNode> Parser::parseIfStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::IF_STATEMENT, getTypeName(ASTNodeType::IF_STATEMENT));

    consume(TokenType::KEYWORD_IF);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_IF, "if"));

    // 条件Expr

    node->addChild(parseExpression());

    // if 后的StmtBlock

    node->addChild(parseStatementBlock());

    // else 部分

    node->addChild(parseElsePart());

    return node;

}

std::shared_ptr<ASTNode> Parser::parseElsePart() {

    if (currentToken().type == TokenType::KEYWORD_ELSE) {

        consume(TokenType::KEYWORD_ELSE);

        // 检查是否是 else if

        if (currentToken().type == TokenType::KEYWORD_IF) {

            auto node = std::make_shared<ASTNode>(ASTNodeType::ELSE_PART, "ElseIf");

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_ELSE, "else"));

            node->addChild(parseIfStatement());

            return node;

        }

        else {

            auto node = std::make_shared<ASTNode>(ASTNodeType::ELSE_PART, "Else");

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_ELSE, "else"));

            node->addChild(parseStatementBlock());

            return node;

        }

    }

    return std::make_shared<ASTNode>(ASTNodeType::EMPTY, "");

}

// ========================================

// 循环结构 (5.0-5.4)

// ========================================

std::shared_ptr<ASTNode> Parser::parseLoopStatement() {

    if (currentToken().type == TokenType::KEYWORD_WHILE) {

        return parseWhileStatement();

    }

    else if (currentToken().type == TokenType::KEYWORD_FOR) {

        return parseForStatement();

    }

    else if (currentToken().type == TokenType::KEYWORD_LOOP) {

        return parseLoop();

    }

    return std::make_shared<ASTNode>(ASTNodeType::ERROR, getTypeName(ASTNodeType::ERROR));

}

std::shared_ptr<ASTNode> Parser::parseWhileStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::WHILE_STATEMENT, getTypeName(ASTNodeType::WHILE_STATEMENT));

    consume(TokenType::KEYWORD_WHILE);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_WHILE, "while"));

    // 条件Expr

    node->addChild(parseExpression());

    // 循环体

    node->addChild(parseStatementBlock());

    return node;

}

std::shared_ptr<ASTNode> Parser::parseForStatement() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::FOR_STATEMENT, getTypeName(ASTNodeType::FOR_STATEMENT));

    consume(TokenType::KEYWORD_FOR);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_FOR, "for"));

    // VarDecl

    node->addChild(parseVariableDeclaration());

    // in

    consume(TokenType::KEYWORD_IN);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_IN, "in"));

    // RangeExpr start..end

    auto startExpr = parseExpression();

    // 如果看到 .., 继续解析endExpr

    if (currentToken().type == TokenType::DOTDOT) {

        auto rangeNode = std::make_shared<ASTNode>(ASTNodeType::EXPRESSION, "Range");

        rangeNode->addChild(startExpr);

        consume(TokenType::DOTDOT);

        rangeNode->addChild(std::make_shared<ASTNode>(ASTNodeType::DOTDOT, ".."));

        rangeNode->addChild(parseExpression());

        node->addChild(rangeNode);

    }

    else {

        node->addChild(startExpr);

    }

    // 循环体

    node->addChild(parseStatementBlock());

    return node;

}

std::shared_ptr<ASTNode> Parser::parseLoop() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::LOOP_STATEMENT, getTypeName(ASTNodeType::LOOP_STATEMENT));

    consume(TokenType::KEYWORD_LOOP);

    node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_LOOP, "loop"));

    // 循环体

    node->addChild(parseStatementBlock());

    return node;

}

std::shared_ptr<ASTNode> Parser::parseBreakContinue() {

    if (currentToken().type == TokenType::KEYWORD_BREAK) {

        auto node = std::make_shared<ASTNode>(ASTNodeType::BREAK_STATEMENT, getTypeName(ASTNodeType::BREAK_STATEMENT));

        consume(TokenType::KEYWORD_BREAK);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_BREAK, "break"));

        // 检查break是否有返回值（如 break 2;）

        if (currentToken().type != TokenType::SEMICOLON) {

            node->addChild(parseExpression());

        }

        consume(TokenType::SEMICOLON);

        return node;

    }

    else {

        auto node = std::make_shared<ASTNode>(ASTNodeType::CONTINUE_STATEMENT, getTypeName(ASTNodeType::CONTINUE_STATEMENT));

        consume(TokenType::KEYWORD_CONTINUE);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_CONTINUE, "continue"));

        consume(TokenType::SEMICOLON);

        return node;

    }

}

// ========================================

// Type和LValue (0.1-0.3)

// ========================================

std::shared_ptr<ASTNode> Parser::parseType() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::TYPE_SPECIFIER, getTypeName(ASTNodeType::TYPE_SPECIFIER));

    if (currentToken().type == TokenType::KEYWORD_I32) {

        consume(TokenType::KEYWORD_I32);

        node->value = "i32";

    }

    else if (currentToken().type == TokenType::OP_AND) {

        // 引用Type &

        consume(TokenType::OP_AND);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_AND, "&"));

        // mut (可选)

        if (currentToken().type == TokenType::KEYWORD_MUT) {

            consume(TokenType::KEYWORD_MUT);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_MUT, "mut"));

        }

        // 嵌套Type

        node->addChild(parseType());

    }

    else if (currentToken().type == TokenType::LBRACKET) {

        // ArrayType [type; n]

        consume(TokenType::LBRACKET);

        node->value = "Array";

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACKET, "["));

        node->addChild(parseType());

        // 检查是否有分号（有分号表示有显式长度）

        if (currentToken().type == TokenType::SEMICOLON) {

            consume(TokenType::SEMICOLON);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::SEMICOLON, ";"));

            // Array大小 - 必须是数字

            if (currentToken().type == TokenType::NUMBER) {

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::NUMBER, currentToken().value));

                consume(TokenType::NUMBER);

            }

        }

        consume(TokenType::RBRACKET);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACKET, "]"));

    }

    else if (currentToken().type == TokenType::LPAREN) {

        // TupleType (type1, type2, ...)

        consume(TokenType::LPAREN);

        node->value = "Tuple";

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::LPAREN, "("));

        if (currentToken().type != TokenType::RPAREN) {

            node->addChild(parseType());

            while (currentToken().type == TokenType::COMMA) {

                consume(TokenType::COMMA);

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::COMMA, ","));

                node->addChild(parseType());

            }

        }

        consume(TokenType::RPAREN);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::RPAREN, ")"));

    }

    return node;

}

std::shared_ptr<ASTNode> Parser::parseVariableAttribute() {

    if (currentToken().type == TokenType::KEYWORD_MUT) {

        consume(TokenType::KEYWORD_MUT);

        auto node = std::make_shared<ASTNode>(ASTNodeType::VARIABLE_ATTRIBUTE, "mut");

        return node;

    }

    return std::make_shared<ASTNode>(ASTNodeType::EMPTY, "");

}

std::shared_ptr<ASTNode> Parser::parseLValue() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::LVALUE, getTypeName(ASTNodeType::LVALUE));

    // 检查是否有 * (解引用)

    if (currentToken().type == TokenType::ASTERISK) {

        consume(TokenType::ASTERISK);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::DEREF, "*"));

        node->addChild(parseLValue());

        return node;

    }

    // 检查是否有 & (取引用)

    if (currentToken().type == TokenType::OP_AND) {

        consume(TokenType::OP_AND);

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_AND, "&"));

        if (currentToken().type == TokenType::KEYWORD_MUT) {

            consume(TokenType::KEYWORD_MUT);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::KEYWORD_MUT, "mut"));

        }

        node->addChild(parseLValue());

        return node;

    }

    // Ident

    if (currentToken().type == TokenType::IDENTIFIER) {

        node->addChild(std::make_shared<ASTNode>(ASTNodeType::IDENTIFIER_EXPR, currentToken().value));

        consume(TokenType::IDENTIFIER);

        // 检查Array下标访问

        while (currentToken().type == TokenType::LBRACKET) {

            consume(TokenType::LBRACKET);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::LBRACKET, "["));

            node->addChild(parseExpression());

            consume(TokenType::RBRACKET);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::RBRACKET, "]"));

        }

        // 检查TupElem访问

        while (currentToken().type == TokenType::DOT) {

            consume(TokenType::DOT);

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::DOT, "."));

            if (currentToken().type == TokenType::NUMBER) {

                node->addChild(std::make_shared<ASTNode>(ASTNodeType::NUMBER, currentToken().value));

                consume(TokenType::NUMBER);

            }

        }

        return node;

    }

    error("LValue");

    return std::make_shared<ASTNode>(ASTNodeType::ERROR, getTypeName(ASTNodeType::ERROR));

}

std::shared_ptr<ASTNode> Parser::parseComparisonOp() {

    auto node = std::make_shared<ASTNode>(ASTNodeType::COMPARISON_OP, getTypeName(ASTNodeType::COMPARISON_OP));

    switch (currentToken().type) {

        case TokenType::OP_EQ:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_EQ, "=="));

            consume(TokenType::OP_EQ);

            break;

        case TokenType::OP_NE:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_NE, "!="));

            consume(TokenType::OP_NE);

            break;

        case TokenType::OP_GT:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_GT, ">"));

            consume(TokenType::OP_GT);

            break;

        case TokenType::OP_GE:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_GE, ">="));

            consume(TokenType::OP_GE);

            break;

        case TokenType::OP_LT:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_LT, "<"));

            consume(TokenType::OP_LT);

            break;

        case TokenType::OP_LE:

            node->addChild(std::make_shared<ASTNode>(ASTNodeType::OP_LE, "<="));

            consume(TokenType::OP_LE);

            break;

        default:

            error("CompOp");

            break;

    }

    return node;

}

// ========================================

// 主解析Func

// ========================================

std::shared_ptr<ASTNode> Parser::parse() {

    return parseProgram();

}

std::string Parser::getTypeName(ASTNodeType type) {

    switch (type) {

        case ASTNodeType::PROGRAM: return "程序";

        case ASTNodeType::DECLARATION_LIST: return "声明列表";

        case ASTNodeType::DECLARATION: return "声明";

        case ASTNodeType::FUNCTION_DECLARATION: return "函数声明";

        case ASTNodeType::FUNCTION_HEAD: return "函数头";

        case ASTNodeType::PARAM_LIST: return "形参列表";

        case ASTNodeType::PARAM: return "";

        case ASTNodeType::STATEMENT_BLOCK: return "块";

        case ASTNodeType::STATEMENT: return "语句";

        case ASTNodeType::VARIABLE_DECLARATION: return "变量声明";

        case ASTNodeType::VARIABLE_DECLARATION_STATEMENT: return "变量声明语句";

        case ASTNodeType::ASSIGNMENT_STATEMENT: return "赋值语句";

        case ASTNodeType::EXPRESSION: return "表达式";

        case ASTNodeType::ADDITIVE_EXPRESSION: return "加法表达式";

        case ASTNodeType::TERM: return "乘除表达式";

        case ASTNodeType::FACTOR: return "因子";

        case ASTNodeType::IDENTIFIER_EXPR: return "标识符表达式";

        case ASTNodeType::NUMBER_EXPR: return "数字表达式";

        case ASTNodeType::CALL_EXPRESSION: return "调用表达式";

        case ASTNodeType::ARG_LIST: return "实参列表";

        case ASTNodeType::IF_STATEMENT: return "if 语句";

        case ASTNodeType::ELSE_PART: return "else 部分";

        case ASTNodeType::WHILE_STATEMENT: return "while 语句";

        case ASTNodeType::FOR_STATEMENT: return "for 语句";

        case ASTNodeType::LOOP_STATEMENT: return "loop 语句";

        case ASTNodeType::BREAK_STATEMENT: return "break 语句";

        case ASTNodeType::CONTINUE_STATEMENT: return "continue 语句";

        case ASTNodeType::RETURN_STATEMENT: return "return 语句";

        case ASTNodeType::TYPE_SPECIFIER: return "类型";

        case ASTNodeType::VARIABLE_ATTRIBUTE: return "变量属性";

        case ASTNodeType::LVALUE: return "左值";

        case ASTNodeType::COMPARISON_EXPR: return "比较表达式";

        case ASTNodeType::COMPARISON_OP: return "比较运算符";

        case ASTNodeType::KEYWORD_I32: return "i32";

        case ASTNodeType::KEYWORD_FN: return "fn";

        case ASTNodeType::KEYWORD_IF: return "if";

        case ASTNodeType::KEYWORD_ELSE: return "else";

        case ASTNodeType::KEYWORD_WHILE: return "while";

        case ASTNodeType::KEYWORD_RETURN: return "return";

        case ASTNodeType::KEYWORD_LET: return "let";

        case ASTNodeType::KEYWORD_MUT: return "mut";

        case ASTNodeType::KEYWORD_FOR: return "for";

        case ASTNodeType::KEYWORD_IN: return "in";

        case ASTNodeType::KEYWORD_LOOP: return "loop";

        case ASTNodeType::KEYWORD_BREAK: return "break";

        case ASTNodeType::KEYWORD_CONTINUE: return "continue";

        case ASTNodeType::OP_ASSIGN: return "=";

        case ASTNodeType::OP_PLUS: return "+";

        case ASTNodeType::OP_MINUS: return "-";

        case ASTNodeType::OP_MULT: return "*";

        case ASTNodeType::DEREF: return "解引用";

        case ASTNodeType::OP_DIV: return "/";

        case ASTNodeType::OP_EQ: return "==";

        case ASTNodeType::OP_GT: return ">";

        case ASTNodeType::OP_GE: return ">=";

        case ASTNodeType::OP_LT: return "<";

        case ASTNodeType::OP_LE: return "<=";

        case ASTNodeType::OP_NE: return "!=";

        case ASTNodeType::OP_AND: return "&";

        case ASTNodeType::LPAREN: return "(";

        case ASTNodeType::RPAREN: return ")";

        case ASTNodeType::LBRACE: return "{";

        case ASTNodeType::RBRACE: return "}";

        case ASTNodeType::LBRACKET: return "[";

        case ASTNodeType::RBRACKET: return "]";

        case ASTNodeType::SEMICOLON: return ";";

        case ASTNodeType::COLON: return ":";

        case ASTNodeType::COMMA: return ",";

        case ASTNodeType::ARROW: return "->";

        case ASTNodeType::DOT: return ".";

        case ASTNodeType::DOTDOT: return "..";

        case ASTNodeType::EMPTY: return "空语句";

        case ASTNodeType::ERROR: return "错误";

        case ASTNodeType::ERROR_IDENTIFIER: return "错误标识符";

        case ASTNodeType::IDENTIFIER: return "标识符";

        case ASTNodeType::NUMBER: return "数字";

        case ASTNodeType::REFERENCE_EXPR: return "引用表达式";

        case ASTNodeType::ARRAY_EXPRESSION: return "数组表达式";

        case ASTNodeType::UNKNOWN: return "未知";

        default: return "未知";

    }

}

void Parser::printAST(std::shared_ptr<ASTNode> node, const std::string& prefix, bool isLast) {

    if (!node) return;

    // 打印当前节点

    std::cout << prefix;

    if (isLast) {

        std::cout << "└── ";

    }

    else {

        std::cout << "├── ";

    }

    std::string typeName = getTypeName(node->type);

    if (!node->value.empty() && node->value != typeName) {

        std::cout << typeName << ": " << node->value;

    }

    else {

        std::cout << typeName;

    }

    std::cout << std::endl;

    // 准备子节点的前缀

    std::string childPrefix = prefix + (isLast ? "    " : "│   ");

    // 递归打印子节点

    for (size_t i = 0; i < node->children.size(); i++) {

        bool isLastChild = (i == node->children.size() - 1);

        printAST(node->children[i], childPrefix, isLastChild);

    }

}

void Parser::printAST(std::shared_ptr<ASTNode> node) {

    if (!node) return;

    printAST(node, "", true);

}

