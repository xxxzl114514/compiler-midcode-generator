#include "lexer.h"







void Lexer::initKeywords() {



    keywords["i32"] = TokenType::KEYWORD_I32;



    keywords["let"] = TokenType::KEYWORD_LET;



    keywords["if"] = TokenType::KEYWORD_IF;



    keywords["else"] = TokenType::KEYWORD_ELSE;



    keywords["while"] = TokenType::KEYWORD_WHILE;



    keywords["return"] = TokenType::KEYWORD_RETURN;



    keywords["mut"] = TokenType::KEYWORD_MUT;



    keywords["fn"] = TokenType::KEYWORD_FN;



    keywords["for"] = TokenType::KEYWORD_FOR;



    keywords["in"] = TokenType::KEYWORD_IN;



    keywords["loop"] = TokenType::KEYWORD_LOOP;



    keywords["break"] = TokenType::KEYWORD_BREAK;



    keywords["continue"] = TokenType::KEYWORD_CONTINUE;



}







Lexer::Lexer(const std::string& s) : source(s), pos(0), line(1), column(1) {



    initKeywords();



}







bool Lexer::skipWhitespace() {



    bool has_skipped = false;



    while (pos < source.length()) {



        char c = source[pos];



        if (c == ' ' || c == '\t' || c == '\r') {



            pos++;



            column++;



            has_skipped = true;



        }



        else if (c == '\n') {



            pos++;



            line++;



            column = 1;



            has_skipped = true;



        }



        else {



            break;



        }



    }



    return has_skipped;



}







bool Lexer::skipComment() {



    if (pos < source.length() && source[pos] == '/' && pos + 1 < source.length()) {



        if (source[pos + 1] == '/') {



            // 单行Comment



            while (pos < source.length() && source[pos] != '\n') {



                pos++;



            }



        }



        else if (source[pos + 1] == '*') {



            // 多行Comment



            pos += 2;



            while (pos + 1 < source.length()) {



                if (source[pos] == '*' && source[pos + 1] == '/') {



                    pos += 2;



                    break;



                }



                if (source[pos] == '\n') {



                    line++;



                    column = 1;



                }



                else {



                    column++;



                }



                pos++;



            }



        }



        else



            return false;   // 跳过单/的情况，防止无限循环



        return true;



    }



    return false;



}







Token Lexer::scanIdentifier() {



    std::string result;



    int startColumn = column;







    while (pos < source.length()) {



        char c = source[pos];



        if (std::isalnum(c) || c == '_') {



            result += c;



            pos++;



            column++;



        }



        else {



            break;



        }



    }







    // 是否是Keyword



    auto it = keywords.find(result);



    if (it != keywords.end()) {



        return Token(it->second, result, line, startColumn);



    }







    return Token(TokenType::IDENTIFIER, result, line, startColumn);



}







Token Lexer::scanNumber() {



    std::string result;



    int startColumn = column;







    while (pos < source.length() && std::isdigit(source[pos])) {



        result += source[pos];



        pos++;



        column++;



    }







    // 如果数字后紧跟下划线或字母，识别为错误Ident



    if (pos < source.length() && (source[pos] == '_' || std::isalpha(source[pos]))){



        while (pos < source.length() && (source[pos] == '_' || std::isalnum(source[pos]))) {



            result += source[pos];



            pos++;



            column++;



        }



        return Token(TokenType::ERROR, result, line, startColumn);



    }







    return Token(TokenType::NUMBER, result, line, startColumn);



}







Token Lexer::scanOperator() {



    int startColumn = column;



    char c = source[pos];



    pos++;



    column++;







    // 先检查是否为双字符算符



    if (pos < source.length()) {



        char next = source[pos];







        if (c == '=' && next == '=') {



            pos++;



            column++;



            return Token(TokenType::OP_EQ, "==", line, startColumn);



        }



        if (c == '!' && next == '=') {



            pos++;



            column++;



            return Token(TokenType::OP_NE, "!=", line, startColumn);



        }



        if (c == '>' && next == '=') {



            pos++;



            column++;



            return Token(TokenType::OP_GE, ">=", line, startColumn);



        }



        if (c == '<' && next == '=') {



            pos++;



            column++;



            return Token(TokenType::OP_LE, "<=", line, startColumn);



        }



        if (c == '-' && next == '>') {



            pos++;



            column++;



            return Token(TokenType::ARROW, "->", line, startColumn);



        }



        if (c == '.' && next == '.') {



            pos++;



            column++;



            return Token(TokenType::DOTDOT, "..", line, startColumn);



        }







        // 单点 . (成员访问/Tuple索引)



        if (c == '.') {



            return Token(TokenType::DOT, ".", line, startColumn);



        }



    }







    // 单字符算符



    switch (c) {



        case '=': return Token(TokenType::OP_ASSIGN, "=", line, startColumn);



        case '+': return Token(TokenType::OP_PLUS, "+", line, startColumn);



        case '-': return Token(TokenType::OP_MINUS, "-", line, startColumn);



        case '*': return Token(TokenType::OP_MULT, "*", line, startColumn);



        case '/': return Token(TokenType::OP_DIV, "/", line, startColumn);



        case '>': return Token(TokenType::OP_GT, ">", line, startColumn);



        case '<': return Token(TokenType::OP_LT, "<", line, startColumn);



        case '&': return Token(TokenType::OP_AND, "&", line, startColumn);



        default: return Token(TokenType::ERROR, std::string(1, c), line, startColumn);



    }



}







std::vector<Token> Lexer::tokenize() {



    std::vector<Token> tokens;



    TokenType lastTokenType = TokenType::END;  // 跟踪前一个 token 的Type







    while (pos < source.length()) {



        while (skipWhitespace() || skipComment())



            ;



        if (pos >= source.length()) break;







        char c = source[pos];







        // Ident或Keyword



        if (std::isalpha(c) || c == '_') {



            tokens.push_back(scanIdentifier());



            lastTokenType = tokens.back().type;



            continue;



        }







        // Number或错误Ident



        if (std::isdigit(c)) {



            tokens.push_back(scanNumber());



            lastTokenType = tokens.back().type;



            continue;



        }







        // 算符



        if (c == '=' || c == '+' || c == '-' || c == '*' || c == '/' ||



            c == '>' || c == '<' || c == '!' || c == '&' || c == '.' ||



            c == '-' || c == '.') {



            // 特殊处理 *：根据前一个 token 的Type区分乘号和解引用



            if (c == '*') {



                int startColumn = column;



                pos++;



                column++;







                // 解引用的情况：* 出现在这些 token 之后



                // 注意：NUMBER 和 IDENTIFIER 后面跟 * 是乘法（如 5 * 6, x * y），不是解引用



                bool isDereference = (



                    lastTokenType == TokenType::END ||



                    lastTokenType == TokenType::OP_ASSIGN ||



                    lastTokenType == TokenType::OP_PLUS ||



                    lastTokenType == TokenType::OP_MINUS ||



                    lastTokenType == TokenType::OP_LT ||



                    lastTokenType == TokenType::OP_GT ||



                    lastTokenType == TokenType::OP_LE ||



                    lastTokenType == TokenType::OP_GE ||



                    lastTokenType == TokenType::OP_EQ ||



                    lastTokenType == TokenType::OP_NE ||



                    lastTokenType == TokenType::LPAREN ||



                    lastTokenType == TokenType::LBRACE ||



                    lastTokenType == TokenType::LBRACKET ||



                    lastTokenType == TokenType::COMMA ||



                    lastTokenType == TokenType::SEMICOLON ||



                    lastTokenType == TokenType::COLON ||



                    lastTokenType == TokenType::KEYWORD_IF ||



                    lastTokenType == TokenType::KEYWORD_WHILE ||



                    lastTokenType == TokenType::KEYWORD_FOR ||



                    lastTokenType == TokenType::KEYWORD_RETURN ||



                    lastTokenType == TokenType::KEYWORD_IN ||



                    lastTokenType == TokenType::KEYWORD_ELSE



                    );







                if (isDereference) {



                    tokens.push_back(Token(TokenType::ASTERISK, "*", line, startColumn));



                }



                else {



                    tokens.push_back(Token(TokenType::OP_MULT, "*", line, startColumn));



                }



                lastTokenType = tokens.back().type;



                continue;



            }







            tokens.push_back(scanOperator());



            lastTokenType = tokens.back().type;



            continue;



        }







        // 其他符号



        int startColumn = column;



        switch (c) {



            case '(': tokens.push_back(Token(TokenType::LPAREN, "(", line, startColumn)); break;



            case ')': tokens.push_back(Token(TokenType::RPAREN, ")", line, startColumn)); break;



            case '{': tokens.push_back(Token(TokenType::LBRACE, "{", line, startColumn)); break;



            case '}': tokens.push_back(Token(TokenType::RBRACE, "}", line, startColumn)); break;



            case '[': tokens.push_back(Token(TokenType::LBRACKET, "[", line, startColumn)); break;



            case ']': tokens.push_back(Token(TokenType::RBRACKET, "]", line, startColumn)); break;



            case ';': tokens.push_back(Token(TokenType::SEMICOLON, ";", line, startColumn)); break;



            case ':': tokens.push_back(Token(TokenType::COLON, ":", line, startColumn)); break;



            case ',': tokens.push_back(Token(TokenType::COMMA, ",", line, startColumn)); break;



            case '#':



                // end符 #: 遇到#时,添加END_MARK token并停止扫描



                tokens.push_back(Token(TokenType::END_MARK, "#", line, startColumn));



                lastTokenType = tokens.back().type;



                pos++;



                column++;



                // 添加END token并返回



                tokens.push_back(Token(TokenType::END, "", line, column));



                return tokens;



            default:



                tokens.push_back(Token(TokenType::UNKNOWN, std::string(1, c), line, startColumn));



                break;



        }



        lastTokenType = tokens.back().type;



        pos++;



        column++;



    }







    tokens.push_back(Token(TokenType::END, "", line, column));



    return tokens;



}







std::string tokenTypeToString(TokenType type) {



    switch (type) {



        case TokenType::KEYWORD_I32: return "KEYWORD_I32";



        case TokenType::KEYWORD_LET: return "KEYWORD_LET";



        case TokenType::KEYWORD_IF: return "KEYWORD_IF";



        case TokenType::KEYWORD_ELSE: return "KEYWORD_ELSE";



        case TokenType::KEYWORD_WHILE: return "KEYWORD_WHILE";



        case TokenType::KEYWORD_RETURN: return "KEYWORD_RETURN";



        case TokenType::KEYWORD_MUT: return "KEYWORD_MUT";



        case TokenType::KEYWORD_FN: return "KEYWORD_FN";



        case TokenType::KEYWORD_FOR: return "KEYWORD_FOR";



        case TokenType::KEYWORD_IN: return "KEYWORD_IN";



        case TokenType::KEYWORD_LOOP: return "KEYWORD_LOOP";



        case TokenType::KEYWORD_BREAK: return "KEYWORD_BREAK";



        case TokenType::KEYWORD_CONTINUE: return "KEYWORD_CONTINUE";



        case TokenType::IDENTIFIER: return "IDENTIFIER";



        case TokenType::NUMBER: return "NUMBER";



        case TokenType::OP_ASSIGN: return "OP_ASSIGN";



        case TokenType::OP_PLUS: return "OP_PLUS";



        case TokenType::OP_MINUS: return "OP_MINUS";



        case TokenType::OP_MULT: return "OP_MULT";



        case TokenType::ASTERISK: return "ASTERISK";



        case TokenType::OP_DIV: return "OP_DIV";



        case TokenType::OP_EQ: return "OP_EQ";



        case TokenType::OP_GT: return "OP_GT";



        case TokenType::OP_GE: return "OP_GE";



        case TokenType::OP_LT: return "OP_LT";



        case TokenType::OP_LE: return "OP_LE";



        case TokenType::OP_NE: return "OP_NE";



        case TokenType::OP_AND: return "OP_AND";



        case TokenType::LPAREN: return "LPAREN";



        case TokenType::RPAREN: return "RPAREN";



        case TokenType::LBRACE: return "LBRACE";



        case TokenType::RBRACE: return "RBRACE";



        case TokenType::LBRACKET: return "LBRACKET";



        case TokenType::RBRACKET: return "RBRACKET";



        case TokenType::SEMICOLON: return "SEMICOLON";



        case TokenType::COLON: return "COLON";



        case TokenType::COMMA: return "COMMA";



        case TokenType::ARROW: return "ARROW";



        case TokenType::DOT: return "DOT";



        case TokenType::DOTDOT: return "DOTDOT";



        case TokenType::END_MARK: return "END_MARK";



        case TokenType::COMMENT: return "COMMENT";



        case TokenType::END: return "END";



        case TokenType::ERROR: return "ERROR";



        case TokenType::UNKNOWN: return "UNKNOWN";



        default: return "UNKNOWN";



    }



}



