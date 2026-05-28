#pragma once



#ifndef LEXER_H



#define LEXER_H







#include <iostream>



#include <string>



#include <vector>



#include <cctype>



#include <unordered_map>







enum class TokenType {



    // Keyword



    KEYWORD_I32,



    KEYWORD_LET,



    KEYWORD_IF,



    KEYWORD_ELSE,



    KEYWORD_WHILE,



    KEYWORD_RETURN,



    KEYWORD_MUT,



    KEYWORD_FN,



    KEYWORD_FOR,



    KEYWORD_IN,



    KEYWORD_LOOP,



    KEYWORD_BREAK,



    KEYWORD_CONTINUE,







    // Ident和字面量



    IDENTIFIER,



    NUMBER,







    // Operator



    OP_ASSIGN,        // =



    OP_PLUS,           // +



    OP_MINUS,          // -



    OP_MULT,           // * (乘法)



    ASTERISK,          // * (解引用)



    OP_DIV,            // /



    OP_EQ,             // ==



    OP_GT,             // >



    OP_GE,             // >=



    OP_LT,             // <



    OP_LE,             // <=



    OP_NE,             // !=



    OP_AND,            // &







    // Delim



    LPAREN,            // (



    RPAREN,            // )



    LBRACE,            // {



    RBRACE,            // }



    LBRACKET,          // [



    RBRACKET,          // ]







    // Sep



    SEMICOLON,         // ;



    COLON,             // :



    COMMA,             // ,







    // Special



    ARROW,             // ->



    DOT,               // . (成员访问/Tuple索引)



    DOTDOT,            // .. (RangeExpr)



    END_MARK,          // # (End符)







    // Comment



    COMMENT,







    // end符



    END,







    // 错误



    ERROR,              // 错误Ident(不以字母或下划线开头的Ident)



    UNKNOWN



};



std::string tokenTypeToString(TokenType type);







struct Token {



    TokenType type;



    std::string value;



    int line;



    int column;







    Token(TokenType t, const std::string& v, int l, int c)



        : type(t), value(v), line(l), column(c) {



    }



};







class Lexer {



private:



    std::string source;



    size_t pos;



    int line;



    int column;







    std::unordered_map<std::string, TokenType> keywords;







    void initKeywords();



    bool skipWhitespace();



    bool skipComment();



    Token scanIdentifier();



    Token scanNumber();



    Token scanOperator();







public:



    Lexer(const std::string& s);



    std::vector<Token> tokenize();



};







#endif



