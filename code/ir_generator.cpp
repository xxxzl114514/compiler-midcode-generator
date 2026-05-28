#include "ir_generator.h"



//==========================================================================

// 辅助方法

//==========================================================================



int IRGenerator::parseIntValue(std::shared_ptr<ASTNode> node) {

    if (node && (node->type == ASTNodeType::NUMBER || node->type == ASTNodeType::NUMBER_EXPR)) {

        return std::stoi(node->value);

    }

    return 0;

}



std::string IRGenerator::getIdentifierName(std::shared_ptr<ASTNode> node) {

    if (node && (node->type == ASTNodeType::IDENTIFIER ||

        node->type == ASTNodeType::IDENTIFIER_EXPR)) {

        return node->value;

    }

    return "";

}



std::string IRGenerator::genUniqueLabel(const std::string& prefix) {

    return ir.newLabel(prefix);

}



// 从ASTType节点解析VarType

VarType IRGenerator::astTypeToVarType(std::shared_ptr<ASTNode> typeNode) {

    if (!typeNode || typeNode->type != ASTNodeType::TYPE_SPECIFIER) {

        return VarType::I32;  // 默认i32

    }



    // 基本Type i32

    if (typeNode->value == "i32") {

        return VarType::I32;

    }



    // 引用Type &i32 或 &mut i32

    // TYPE_SPECIFIER children: [OP_AND, KEYWORD_MUT?, nested_type]

    if (!typeNode->children.empty() && typeNode->children[0]->type == ASTNodeType::OP_AND) {

        // 检查是否有 mut

        for (const auto& child : typeNode->children) {

            if (child->type == ASTNodeType::KEYWORD_MUT) {

                return VarType::MUT_REF;

            }

        }

        return VarType::REF;

    }



    // ArrayType [i32; n]

    if (typeNode->value == "Array" || typeNode->value == "Array") {

        return VarType::ARRAY;

    }



    // TupleType (i32, i32)

    if (typeNode->value == "Tuple" || typeNode->value == "Tuple") {

        return VarType::TUPLE;

    }



    return VarType::I32;

}



VarType IRGenerator::parseTypeFromNode(std::shared_ptr<ASTNode> typeNode) {

    return astTypeToVarType(typeNode);

}



//==========================================================================

// 顶层：生成整个程序的IR

//==========================================================================



void IRGenerator::generate(std::shared_ptr<ASTNode> ast) {

    if (!ast || ast->type != ASTNodeType::PROGRAM) return;



    // 第一遍：收集所有FuncDecl（用于Func调用检查）

    for (const auto& child : ast->children) {

        if (child->type == ASTNodeType::FUNCTION_DECLARATION) {

            auto funcHead = child->children[0];  // FUNCTION_HEAD

            std::string funcName;

            std::vector<std::pair<std::string, VarType>> params;

            bool hasReturnType;

            VarType returnType;

            genFunctionHead(funcHead, funcName, params, hasReturnType, returnType);



            Symbol funcSym;

            funcSym.name = funcName;

            funcSym.isFunction = true;

            funcSym.paramTypes.clear();

            funcSym.paramNames.clear();

            for (const auto& p : params) {

                funcSym.paramTypes.push_back(p.second);

                funcSym.paramNames.push_back(p.first);

            }

            funcSym.hasReturnType = hasReturnType;

            funcSym.returnType = returnType;

            symtab.insertGlobal(funcName, funcSym);

        }

    }



    // 第二遍：为每个Decl生成IR

    for (const auto& child : ast->children) {

        if (child->type == ASTNodeType::FUNCTION_DECLARATION) {

            genFunctionDeclaration(child);

        } else if (child->type == ASTNodeType::VARIABLE_DECLARATION_STATEMENT) {

            genVariableDeclarationStatement(child);

        }

    }

}



//==========================================================================

// FuncDecl

//==========================================================================



void IRGenerator::genFunctionDeclaration(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::FUNCTION_DECLARATION) return;



    // FUNCTION_DECLARATION children: [FUNCTION_HEAD, STATEMENT_BLOCK]

    auto funcHead = node->children[0];

    auto stmtBlock = node->children[1];



    std::string funcName;

    std::vector<std::pair<std::string, VarType>> params;

    bool hasReturnType;

    VarType returnType;



    genFunctionHead(funcHead, funcName, params, hasReturnType, returnType);

    currentFunc = funcName;



    // 发射Func开始

    ir.emit(IROp::FUNC_BEGIN, funcName);

    ir.comment("函数 " + funcName + " 开始");



    // 进入Func作用域

    symtab.enterScope();



    // 注册参数到符号表

    for (const auto& p : params) {

        Symbol paramSym;

        paramSym.name = p.first;

        paramSym.type = p.second;

        paramSym.isMutable = true;  // mut参数是可变的

        paramSym.isParam = true;

        paramSym.isFunction = false;

        symtab.insert(p.first, paramSym);

    }



    // 生成StmtBlock的IR

    genStatementBlock(stmtBlock);



    // 如果Func没有显式return且无返回Type，添加隐式return

    // 检查最后一条Instruction是否是return

    if (!hasReturnType) {

        if (ir.instructions.empty() ||

            (ir.instructions.back().op != IROp::RET &&

                ir.instructions.back().op != IROp::RET_VOID)) {

            ir.emit(IROp::RET_VOID);

        }

    } else {

        // 有返回Type但没看到return（尽量保证安全）

        if (ir.instructions.empty() ||

            (ir.instructions.back().op != IROp::RET &&

                ir.instructions.back().op != IROp::RET_VOID)) {

            ir.emit(IROp::RET, "0");  // 默认返回0

        }

    }



    // 离开Func作用域

    symtab.exitScope();



    // 发射FuncEnd

    ir.emit(IROp::FUNC_END, funcName);

    ir.comment("函数 " + funcName + " 结束");

    if (node->children.size() < 3) {  // hack to check if there are more functions

        // don't add extra newline

    }



    currentFunc = "";

}



void IRGenerator::genFunctionHead(std::shared_ptr<ASTNode> node,

    std::string& funcName,

    std::vector<std::pair<std::string, VarType>>& params,

    bool& hasReturnType, VarType& returnType) {



    if (!node || node->type != ASTNodeType::FUNCTION_HEAD) return;



    // FUNCTION_HEAD children:

    //   0: KEYWORD_FN

    //   1: IDENTIFIER

    //   2: LPAREN

    //   3: PARAM_LIST? (optional)

    //   4: RPAREN

    //   5: ARROW? (optional, if return type)

    //   6: TYPE_SPECIFIER? (optional, if return type)



    funcName = getIdentifierName(node->children[1]);

    params.clear();

    hasReturnType = false;

    returnType = VarType::UNKNOWN;



    // 查找 PARAM_LIST 和 RPAREN 以及可能的返回Type

    for (size_t i = 2; i < node->children.size(); i++) {

        auto& child = node->children[i];

        if (child->type == ASTNodeType::PARAM_LIST) {

            genParamList(child, params);

        } else if (child->type == ASTNodeType::ARROW) {

            hasReturnType = true;

            if (i + 1 < node->children.size()) {

                returnType = astTypeToVarType(node->children[i + 1]);

            }

        }

    }

}



void IRGenerator::genParamList(std::shared_ptr<ASTNode> node,

    std::vector<std::pair<std::string, VarType>>& params) {



    if (!node || node->type != ASTNodeType::PARAM_LIST) return;



    // PARAM_LIST children: [PARAM, COMMA, PARAM, COMMA, ...]

    for (const auto& child : node->children) {

        if (child->type == ASTNodeType::PARAM) {

            params.push_back(genParam(child));

        }

    }

}



std::pair<std::string, VarType> IRGenerator::genParam(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::PARAM)

        return { "", VarType::UNKNOWN };



    // PARAM children: [VARIABLE_ATTRIBUTE, IDENTIFIER, COLON, TYPE_SPECIFIER]

    std::string paramName;

    VarType paramType = VarType::I32;



    for (const auto& child : node->children) {

        if (child->type == ASTNodeType::IDENTIFIER) {

            paramName = child->value;

        } else if (child->type == ASTNodeType::TYPE_SPECIFIER) {

            paramType = astTypeToVarType(child);

        }

    }



    return { paramName, paramType };

}



//==========================================================================

// StmtBlock和Stmt

//==========================================================================



void IRGenerator::genStatementBlock(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::STATEMENT_BLOCK) return;



    // STATEMENT_BLOCK children: [LBRACE, (STATEMENT | actual)*, (EMPTY), RBRACE]

    for (const auto& child : node->children) {

        // 跳过括号和空标记

        if (child->type == ASTNodeType::LBRACE ||

            child->type == ASTNodeType::RBRACE ||

            child->type == ASTNodeType::SEMICOLON ||

            child->type == ASTNodeType::EMPTY) {

            continue;

        }



        if (child->type == ASTNodeType::STATEMENT) {

            // STATEMENT 包裹节点，取出内部实际Stmt

            for (const auto& sub : child->children) {

                genStatement(sub);

            }

        } else {

            // 直接处理

            genStatement(child);

        }

    }

}



std::string IRGenerator::genStatementBlockExpr(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::STATEMENT_BLOCK) return "";



    std::string lastValue;



    // 遍历StmtBlock中的Stmt，最后一个Expr的值是结果

    for (size_t i = 0; i < node->children.size(); i++) {

        auto& child = node->children[i];

        ASTNodeType t = child->type;



        if (t == ASTNodeType::STATEMENT) {

            // 处理STATEMENT包裹的Stmt

            auto& stmtChildren = child->children;

            for (size_t j = 0; j < stmtChildren.size(); j++) {

                auto& sc = stmtChildren[j];

                if (sc->type == ASTNodeType::NUMBER_EXPR) {

                    lastValue = sc->value;

                } else if (sc->type == ASTNodeType::IDENTIFIER_EXPR) {

                    lastValue = sc->value;

                } else if (sc->type == ASTNodeType::ADDITIVE_EXPRESSION ||

                    sc->type == ASTNodeType::TERM ||

                    sc->type == ASTNodeType::COMPARISON_EXPR ||

                    sc->type == ASTNodeType::EXPRESSION) {

                    lastValue = genExpression(sc);

                } else if (sc->type == ASTNodeType::CALL_EXPRESSION) {

                    lastValue = genCallExpression(sc);

                } else if (sc->type == ASTNodeType::NUMBER ||

                    sc->type == ASTNodeType::NUMBER_EXPR) {

                    lastValue = sc->value;

                } else if (sc->type == ASTNodeType::IDENTIFIER) {

                    lastValue = sc->value;

                }

            }

        } else if (t == ASTNodeType::RETURN_STATEMENT) {

            genReturnStatement(child);

        } else if (t == ASTNodeType::VARIABLE_DECLARATION_STATEMENT) {

            genVariableDeclarationStatement(child);

        } else if (t == ASTNodeType::ASSIGNMENT_STATEMENT) {

            genAssignmentStatement(child);

        } else if (t == ASTNodeType::IF_STATEMENT) {

            // if 作为Expr

            lastValue = genFactor(child);

        } else if (t == ASTNodeType::LOOP_STATEMENT) {

            // loop 作为Expr

            lastValue = genFactor(child);

        } else if (t == ASTNodeType::WHILE_STATEMENT) {

            genWhileStatement(child);

        } else if (t == ASTNodeType::FOR_STATEMENT) {

            genForStatement(child);

        } else if (t == ASTNodeType::BREAK_STATEMENT) {

            genBreakStatement(child);

        } else if (t == ASTNodeType::CONTINUE_STATEMENT) {

            genContinueStatement(child);

        }

    }



    if (lastValue.empty()) lastValue = "0";

    return lastValue;

}



void IRGenerator::genStatement(std::shared_ptr<ASTNode> node) {

    if (!node) return;



    // 如果是 STATEMENT 包裹节点，递归处理其第一个子节点

    if (node->type == ASTNodeType::STATEMENT) {

        if (!node->children.empty()) {

            genStatement(node->children[0]);

        }

        return;

    }



    switch (node->type) {

    case ASTNodeType::RETURN_STATEMENT:

        genReturnStatement(node);

        break;



    case ASTNodeType::VARIABLE_DECLARATION_STATEMENT:

        genVariableDeclarationStatement(node);

        break;



    case ASTNodeType::ASSIGNMENT_STATEMENT:

        genAssignmentStatement(node);

        break;



    case ASTNodeType::IF_STATEMENT:

        genIfStatement(node);

        break;



    case ASTNodeType::WHILE_STATEMENT:

        genWhileStatement(node);

        break;



    case ASTNodeType::FOR_STATEMENT:

        genForStatement(node);

        break;



    case ASTNodeType::LOOP_STATEMENT:

        genLoopStatement(node);

        break;



    case ASTNodeType::BREAK_STATEMENT:

        genBreakStatement(node);

        break;



    case ASTNodeType::CONTINUE_STATEMENT:

        genContinueStatement(node);

        break;



    case ASTNodeType::STATEMENT_BLOCK:

        genStatementBlock(node);

        break;



    case ASTNodeType::EMPTY:

        // 空Stmt，不生成代码

        break;



    default:

        // ExprStmt: a;  1+2;  f(); 等

        // 计算Expr但丢弃结果

        genExpression(node);

        break;

    }

}



//==========================================================================

// VarDecl

//==========================================================================



void IRGenerator::genVariableDeclarationStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::VARIABLE_DECLARATION_STATEMENT) return;



    // VARIABLE_DECLARATION_STATEMENT children:

    //   [KEYWORD_LET, VARIABLE_DECLARATION, (OP_ASSIGN, Expression)?, SEMICOLON]



    auto varDecl = node->children[1];  // VARIABLE_DECLARATION



    // 从 VARIABLE_DECLARATION 中提取信息

    std::string varName;

    bool isMutable = false;

    VarType varType = VarType::I32;



    // VARIABLE_DECLARATION children:

    //   [VARIABLE_ATTRIBUTE, IDENTIFIER, (COLON, TYPE_SPECIFIER)?]

    for (const auto& child : varDecl->children) {

        if (child->type == ASTNodeType::IDENTIFIER) {

            varName = child->value;

        } else if (child->type == ASTNodeType::VARIABLE_ATTRIBUTE) {

            isMutable = (child->value == "mut");

        } else if (child->type == ASTNodeType::TYPE_SPECIFIER) {

            varType = astTypeToVarType(child);

        }

    }



    if (varName.empty()) return;  // 无法获取Var名则跳过



    // 注册到符号表

    Symbol varSym;

    varSym.name = varName;

    varSym.type = varType;

    varSym.isMutable = isMutable;

    varSym.isFunction = false;

    varSym.isParam = false;

    symtab.insert(varName, varSym);



    // 查找是否有赋值初始化 (OP_ASSIGN)

    bool hasInit = false;

    for (size_t i = 0; i < node->children.size(); i++) {

        if (node->children[i]->type == ASTNodeType::OP_ASSIGN) {

            hasInit = true;

            if (i + 1 < node->children.size()) {

                std::string initVal = genExpression(node->children[i + 1]);

                ir.emit(IROp::DECL, initVal, "", varName);

            }

            break;

        }

    }



    if (!hasInit) {

        ir.emit(IROp::DECL_NOINIT, "", "", varName);

    }

}



//==========================================================================

// 赋值Stmt

//==========================================================================



void IRGenerator::genAssignmentStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::ASSIGNMENT_STATEMENT) return;



    // ASSIGNMENT_STATEMENT children: [LVALUE, OP_ASSIGN, Expression, SEMICOLON]

    auto lvalue = node->children[0];

    auto expr = node->children[2];  // children[1] 是 OP_ASSIGN



    std::string valueTemp = genExpression(expr);

    genLValueStore(lvalue, valueTemp);

}



void IRGenerator::genLValueStore(std::shared_ptr<ASTNode> lvalueNode,

    const std::string& valueTemp) {

    if (!lvalueNode || lvalueNode->type != ASTNodeType::LVALUE) return;



    // LVALUE children 结构:

    // 情况1: [IDENTIFIER_EXPR] - 简单Var

    // 情况2: [IDENTIFIER_EXPR, LBRACKET, Expression, RBRACKET, ...] - Array下标

    // 情况3: [IDENTIFIER_EXPR, DOT, NUMBER, ...] - Tuple字段

    // 情况4: [DEREF, LVALUE] - 解引用赋值



    if (lvalueNode->children.empty()) return;



    auto& first = lvalueNode->children[0];



    if (first->type == ASTNodeType::IDENTIFIER_EXPR) {

        std::string baseVar = first->value;



        // 检查是否有下标或字段访问

        bool hasSubscript = false;

        bool hasField = false;



        for (size_t i = 1; i < lvalueNode->children.size(); i++) {

            if (lvalueNode->children[i]->type == ASTNodeType::LBRACKET) {

                hasSubscript = true;

                // 下一个是Expr，再下一个是 RBRACKET

                if (i + 1 < lvalueNode->children.size()) {

                    std::string index = genExpression(lvalueNode->children[i + 1]);

                    ir.emit(IROp::STORE, baseVar, index, valueTemp);

                }

                i += 2;  // 跳过 Expression 和 RBRACKET

            } else if (lvalueNode->children[i]->type == ASTNodeType::DOT) {

                hasField = true;

                // Tuple字段访问，简化处理

                if (i + 1 < lvalueNode->children.size()) {

                    std::string fieldIdx = lvalueNode->children[i + 1]->value;

                    // 对于Tuple字段 .0, .1: 可以当作Array下标处理

                    ir.emit(IROp::STORE, baseVar, fieldIdx, valueTemp);

                }

                i += 1;

            }

        }



        if (!hasSubscript && !hasField) {

            // 简单Var赋值

            ir.emit(IROp::ASSIGN, valueTemp, "", baseVar);

        }

    } else if (first->type == ASTNodeType::DEREF) {

        // *ptr = value

        // lvalueNode children: [DEREF "*", LVALUE]

        if (lvalueNode->children.size() >= 2) {

            std::string ptrVal = genLValueRead(lvalueNode->children[1]);

            ir.emit(IROp::DEREF_STORE, ptrVal, valueTemp);

        }

    } else if (first->type == ASTNodeType::OP_AND) {

        // &mut var = value -- 简化处理，直接对内部Var赋值

        if (lvalueNode->children.size() >= 3) {

            // children: [OP_AND, KEYWORD_MUT?, LVALUE]

            size_t lvIdx = (lvalueNode->children.size() >= 3 &&

                lvalueNode->children[1]->type == ASTNodeType::KEYWORD_MUT) ? 2 : 1;

            genLValueStore(lvalueNode->children[lvIdx], valueTemp);

        }

    }

}



std::string IRGenerator::genLValueRead(std::shared_ptr<ASTNode> lvalueNode) {

    if (!lvalueNode || lvalueNode->type != ASTNodeType::LVALUE) return "0";



    // 类似 genLValueStore 但生成读取代码

    if (lvalueNode->children.empty()) return "0";



    auto& first = lvalueNode->children[0];



    if (first->type == ASTNodeType::IDENTIFIER_EXPR) {

        std::string baseVar = first->value;



        for (size_t i = 1; i < lvalueNode->children.size(); i++) {

            if (lvalueNode->children[i]->type == ASTNodeType::LBRACKET) {

                if (i + 1 < lvalueNode->children.size()) {

                    std::string index = genExpression(lvalueNode->children[i + 1]);

                    std::string temp = ir.newTemp();

                    ir.emit(IROp::LOAD, baseVar, index, temp);

                    return temp;

                }

            } else if (lvalueNode->children[i]->type == ASTNodeType::DOT) {

                if (i + 1 < lvalueNode->children.size()) {

                    std::string fieldIdx = lvalueNode->children[i + 1]->value;

                    std::string temp = ir.newTemp();

                    ir.emit(IROp::LOAD, baseVar, fieldIdx, temp);

                    return temp;

                }

            }

        }

        return baseVar;  // 简单Var，直接返回Var名

    }



    if (first->type == ASTNodeType::DEREF) {

        // *ptr → 需要解引用读取

        if (lvalueNode->children.size() >= 2) {

            std::string ptrVal = genLValueRead(lvalueNode->children[1]);

            std::string temp = ir.newTemp();

            ir.emit(IROp::DEREF, ptrVal, "", temp);

            return temp;

        }

    }



    return "0";

}



//==========================================================================

// Expr

//==========================================================================



std::string IRGenerator::genExpression(std::shared_ptr<ASTNode> node) {

    if (!node) return "0";



    switch (node->type) {

    case ASTNodeType::NUMBER:

    case ASTNodeType::NUMBER_EXPR:

        return node->value;



    case ASTNodeType::IDENTIFIER:

    case ASTNodeType::IDENTIFIER_EXPR:

        return node->value;



    case ASTNodeType::ADDITIVE_EXPRESSION:

        return genAdditiveExpression(node);



    case ASTNodeType::TERM:

        return genTerm(node);



    case ASTNodeType::COMPARISON_EXPR:

        return genComparisonExpr(node);



    case ASTNodeType::CALL_EXPRESSION:

        return genCallExpression(node);



    case ASTNodeType::FACTOR:

        return genFactor(node);



    case ASTNodeType::DEREF:

        return genFactor(node);



    case ASTNodeType::REFERENCE_EXPR:

        return genFactor(node);



    case ASTNodeType::ARRAY_EXPRESSION:

        return genArrayExpression(node);



    case ASTNodeType::EXPRESSION:

        // 可能是 Range Expr

        if (!node->children.empty()) {

            return genExpression(node->children[0]);

        }

        return "0";



    case ASTNodeType::IF_STATEMENT:

        // if 作为Expr

        return genFactor(node);



    case ASTNodeType::LOOP_STATEMENT:

        // loop 作为Expr

        return genFactor(node);



    case ASTNodeType::STATEMENT_BLOCK:

        // 块作为Expr

        return genStatementBlockExpr(node);



    case ASTNodeType::EMPTY:

        return "0";



    case ASTNodeType::STATEMENT:

        // STATEMENT包裹的ExprStmt

        if (!node->children.empty()) {

            for (auto& child : node->children) {

                std::string result = genExpression(child);

                if (!result.empty() && result != "0") return result;

            }

        }

        return "0";



    default:

        // 尝试处理Unknown节点

        if (!node->children.empty()) {

            return genExpression(node->children[0]);

        }

        return "0";

    }

}



std::string IRGenerator::genAdditiveExpression(std::shared_ptr<ASTNode> node) {

    if (!node) return "0";



    // ADDITIVE_EXPRESSION children: [left, OP_PLUS/OP_MINUS, right]

    if (node->type == ASTNodeType::ADDITIVE_EXPRESSION &&

        node->children.size() >= 3) {

        std::string left = genExpression(node->children[0]);

        std::string right = genExpression(node->children[2]);

        std::string temp = ir.newTemp();



        if (node->children[1]->type == ASTNodeType::OP_PLUS) {

            ir.emit(IROp::ADD, left, right, temp);

        } else if (node->children[1]->type == ASTNodeType::OP_MINUS) {

            ir.emit(IROp::SUB, left, right, temp);

        }

        return temp;

    }

    // 否则直接当作子Expr处理

    return genExpression(node);

}



std::string IRGenerator::genTerm(std::shared_ptr<ASTNode> node) {

    if (!node) return "0";



    // TERM children: [left, OP_MULT/OP_DIV/OP_AND, right]

    if (node->type == ASTNodeType::TERM && node->children.size() >= 3) {

        std::string left = genExpression(node->children[0]);

        std::string right = genExpression(node->children[2]);

        std::string temp = ir.newTemp();



        auto& opNode = node->children[1];

        if (opNode->type == ASTNodeType::OP_MULT) {

            ir.emit(IROp::MUL, left, right, temp);

        } else if (opNode->type == ASTNodeType::OP_DIV) {

            ir.emit(IROp::DIV, left, right, temp);

        } else if (opNode->type == ASTNodeType::OP_AND) {

            // & 可以是位与（此处当作乘法处理标记）

            ir.emit(IROp::MUL, left, right, temp);

        }

        return temp;

    }

    return genExpression(node);

}



std::string IRGenerator::genComparisonExpr(std::shared_ptr<ASTNode> node) {

    if (!node) return "0";



    // COMPARISON_EXPR children: [left, COMPARISON_OP, right]

    if (node->type == ASTNodeType::COMPARISON_EXPR && node->children.size() >= 3) {

        std::string left = genExpression(node->children[0]);

        std::string right = genExpression(node->children[2]);

        std::string temp = ir.newTemp();



        // COMPARISON_OP children: [OP_EQ/OP_NE/OP_GT/OP_GE/OP_LT/OP_LE]

        auto& compOpNode = node->children[1];

        ASTNodeType opType = ASTNodeType::UNKNOWN;

        if (!compOpNode->children.empty()) {

            opType = compOpNode->children[0]->type;

        }



        switch (opType) {

        case ASTNodeType::OP_EQ: ir.emit(IROp::EQ, left, right, temp); break;

        case ASTNodeType::OP_NE: ir.emit(IROp::NE, left, right, temp); break;

        case ASTNodeType::OP_GT: ir.emit(IROp::GT, left, right, temp); break;

        case ASTNodeType::OP_GE: ir.emit(IROp::GE, left, right, temp); break;

        case ASTNodeType::OP_LT: ir.emit(IROp::LT, left, right, temp); break;

        case ASTNodeType::OP_LE: ir.emit(IROp::LE, left, right, temp); break;

        default: temp = "0"; break;

        }

        return temp;

    }

    return genExpression(node);

}



std::string IRGenerator::genFactor(std::shared_ptr<ASTNode> node) {

    if (!node) return "0";



    switch (node->type) {

    case ASTNodeType::NUMBER_EXPR:

    case ASTNodeType::NUMBER:

        return node->value;



    case ASTNodeType::IDENTIFIER_EXPR:

    case ASTNodeType::IDENTIFIER:

        return node->value;



    case ASTNodeType::CALL_EXPRESSION:

        return genCallExpression(node);



    case ASTNodeType::DEREF: {

        // DEREF children: [factor]

        std::string inner = genFactor(node->children[0]);

        std::string temp = ir.newTemp();

        ir.emit(IROp::DEREF, inner, "", temp);

        return temp;

    }



    case ASTNodeType::REFERENCE_EXPR: {

        // REFERENCE_EXPR children: [OP_AND, KEYWORD_MUT?, factor]

        std::string inner;

        for (const auto& child : node->children) {

            if (child->type != ASTNodeType::OP_AND &&

                child->type != ASTNodeType::KEYWORD_MUT) {

                inner = genFactor(child);

                break;

            }

        }

        std::string temp = ir.newTemp();

        ir.emit(IROp::ADDR, inner, "", temp);

        return temp;

    }



    case ASTNodeType::FACTOR: {

        // FACTOR 是包裹节点

        if (node->value == "ParenExpr" || node->value == "Tuple" ||

            node->value == "ArrElem" || node->value == "TupElem") {

            // 递归处理内部

            std::string innerResult;

            for (const auto& child : node->children) {

                if (child->type == ASTNodeType::LPAREN ||

                    child->type == ASTNodeType::RPAREN ||

                    child->type == ASTNodeType::LBRACKET ||

                    child->type == ASTNodeType::RBRACKET ||

                    child->type == ASTNodeType::COMMA ||

                    child->type == ASTNodeType::DOT ||

                    child->type == ASTNodeType::NUMBER) {

                    // 跳过Sep和标点符号

                    if (child->type == ASTNodeType::NUMBER && node->value == "TupElem") {

                        innerResult = child->value;

                    }

                    continue;

                }

                std::string res = genFactor(child);

                if (!res.empty() && res != "0") innerResult = res;

            }

            return innerResult.empty() ? "0" : innerResult;

        }

        // 否则当作普通Expr

        if (!node->children.empty()) {

            return genFactor(node->children[0]);

        }

        return "0";

    }



    case ASTNodeType::ADDITIVE_EXPRESSION:

        return genAdditiveExpression(node);



    case ASTNodeType::TERM:

        return genTerm(node);



    case ASTNodeType::COMPARISON_EXPR:

        return genComparisonExpr(node);



    case ASTNodeType::IF_STATEMENT: {

        // if 作为Expr: if cond { expr1 } else { expr2 }

        // AST: [KEYWORD_IF, Expression, StatementBlock/Expression, (KEYWORD_ELSE, elsepart)]

        std::string cond = genExpression(node->children[1]);

        std::string resultTemp = ir.newTemp();

        std::string elseLabel = genUniqueLabel("else");

        std::string endLabel = genUniqueLabel("endif");



        ir.emit(IROp::JZ, cond, elseLabel);



        // then 分支

        std::string thenVal;

        auto& thenNode = node->children[2];

        if (thenNode->type == ASTNodeType::STATEMENT_BLOCK) {

            thenVal = genStatementBlockExpr(thenNode);

        } else {

            thenVal = genExpression(thenNode);

        }

        ir.emit(IROp::ASSIGN, thenVal, "", resultTemp);

        ir.emit(IROp::JMP, endLabel);



        // else 分支

        ir.emitLabel(elseLabel);

        // children[3] 是 KEYWORD_ELSE, children[4] 是 else 分支

        if (node->children.size() >= 5) {

            auto& elseNode = node->children[4];

            std::string elseVal;

            if (elseNode->type == ASTNodeType::STATEMENT_BLOCK) {

                elseVal = genStatementBlockExpr(elseNode);

            } else {

                elseVal = genExpression(elseNode);

            }

            ir.emit(IROp::ASSIGN, elseVal, "", resultTemp);

        } else {

            ir.emit(IROp::ASSIGN, "0", "", resultTemp);

        }



        ir.emitLabel(endLabel);

        return resultTemp;

    }



    case ASTNodeType::LOOP_STATEMENT: {

        // loop 作为Expr: loop { break value; }

        std::string beginLabel = genUniqueLabel("loop");

        std::string endLabel = genUniqueLabel("loop_end");

        std::string resultTemp = ir.newTemp();



        LoopLabels labels;

        labels.startLabel = beginLabel;

        labels.endLabel = endLabel;

        labels.continueLabel = beginLabel;

        loopStack.push(labels);



        std::string savedBreakValTemp = breakValueTemp;

        breakValueTemp = resultTemp;



        ir.emitLabel(beginLabel);

        // children: [KEYWORD_LOOP, STATEMENT_BLOCK]

        genStatementBlock(node->children[1]);

        ir.emit(IROp::JMP, beginLabel);

        ir.emitLabel(endLabel);



        breakValueTemp = savedBreakValTemp;

        loopStack.pop();

        return resultTemp;

    }



    case ASTNodeType::ARRAY_EXPRESSION:

        return genArrayExpression(node);



    case ASTNodeType::EMPTY:

        return "0";



    default:

        if (!node->children.empty()) {

            return genFactor(node->children[0]);

        }

        return "0";

    }

}



//==========================================================================

// Func调用

//==========================================================================



std::string IRGenerator::genCallExpression(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::CALL_EXPRESSION) return "0";



    // CALL_EXPRESSION children:

    //   [IDENTIFIER, LPAREN, ARG_LIST?, RPAREN]

    std::string funcName = getIdentifierName(node->children[0]);



    // 收集参数

    std::vector<std::string> args;

    for (size_t i = 2; i < node->children.size(); i++) {

        if (node->children[i]->type == ASTNodeType::ARG_LIST) {

            // ARG_LIST children: [Expression, COMMA, Expression, ...]

            for (const auto& argChild : node->children[i]->children) {

                if (argChild->type != ASTNodeType::COMMA) {

                    args.push_back(genExpression(argChild));

                }

            }

        } else if (node->children[i]->type == ASTNodeType::RPAREN) {

            break;

        } else if (node->children[i]->type == ASTNodeType::LPAREN) {

            continue;

        }

    }



    // 发射参数传递Instruction

    for (const auto& arg : args) {

        ir.emit(IROp::PARAM, arg);

    }



    // 发射Func调用

    std::string resultTemp = ir.newTemp();

    ir.emit(IROp::CALL, funcName, std::to_string(args.size()), resultTemp);

    return resultTemp;

}



//==========================================================================

// 控制流

//==========================================================================



void IRGenerator::genIfStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::IF_STATEMENT) return;



    // IF_STATEMENT children:

    //   [KEYWORD_IF, Expression, StatementBlock, ELSE_PART?]

    auto condition = node->children[1];

    auto thenBlock = node->children[2];



    std::string cond = genExpression(condition);

    std::string elseLabel = genUniqueLabel("else");

    std::string endLabel = genUniqueLabel("endif");



    ir.comment("if 语句");

    ir.emit(IROp::JZ, cond, elseLabel);



    // then 分支

    if (thenBlock->type == ASTNodeType::STATEMENT_BLOCK) {

        genStatementBlock(thenBlock);

    } else {

        genStatement(thenBlock);

    }



    // 检查是否有 else 分支

    bool hasElse = false;

    for (size_t i = 3; i < node->children.size(); i++) {

        if (node->children[i]->type == ASTNodeType::ELSE_PART ||

            node->children[i]->type == ASTNodeType::KEYWORD_ELSE) {

            hasElse = true;

            break;

        }

    }



    if (hasElse) {

        ir.emit(IROp::JMP, endLabel);

    }

    ir.emitLabel(elseLabel);



    // 处理 else 部分

    for (size_t i = 3; i < node->children.size(); i++) {

        auto& child = node->children[i];

        if (child->type == ASTNodeType::ELSE_PART) {

            // ELSE_PART children: [KEYWORD_ELSE, IfStatement | StatementBlock]

            for (size_t j = 1; j < child->children.size(); j++) {

                auto& elseChild = child->children[j];

                if (elseChild->type == ASTNodeType::IF_STATEMENT) {

                    genIfStatement(elseChild);

                } else if (elseChild->type == ASTNodeType::STATEMENT_BLOCK) {

                    genStatementBlock(elseChild);

                }

            }

        } else if (child->type == ASTNodeType::KEYWORD_ELSE) {

            // else 后直接跟StmtBlock（作为Expr时的if）

            if (i + 1 < node->children.size()) {

                auto& elseNode = node->children[i + 1];

                if (elseNode->type == ASTNodeType::STATEMENT_BLOCK) {

                    genStatementBlock(elseNode);

                } else if (elseNode->type == ASTNodeType::IF_STATEMENT) {

                    genIfStatement(elseNode);

                }

            }

        }

    }



    ir.emitLabel(endLabel);

}



void IRGenerator::genWhileStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::WHILE_STATEMENT) return;



    // WHILE_STATEMENT children: [KEYWORD_WHILE, Expression, StatementBlock]

    std::string beginLabel = genUniqueLabel("while");

    std::string endLabel = genUniqueLabel("while_end");



    LoopLabels labels;

    labels.startLabel = beginLabel;

    labels.endLabel = endLabel;

    labels.continueLabel = beginLabel;

    loopStack.push(labels);



    ir.comment("while 循环开始");

    ir.emitLabel(beginLabel);



    // 条件判断

    std::string cond = genExpression(node->children[1]);

    ir.emit(IROp::JZ, cond, endLabel);



    // 循环体

    genStatementBlock(node->children[2]);



    ir.emit(IROp::JMP, beginLabel);

    ir.emitLabel(endLabel);

    ir.comment("while 循环结束");



    loopStack.pop();

}



void IRGenerator::genForStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::FOR_STATEMENT) return;



    // FOR_STATEMENT children:

    //   [KEYWORD_FOR, VARIABLE_DECLARATION, KEYWORD_IN, range/expression, StatementBlock]



    // 获取循环Var名

    std::string loopVar;

    auto& varDecl = node->children[1];

    for (const auto& child : varDecl->children) {

        if (child->type == ASTNodeType::IDENTIFIER) {

            loopVar = child->value;

        }

    }



    // 注册循环Var

    Symbol loopVarSym;

    loopVarSym.name = loopVar;

    loopVarSym.type = VarType::I32;

    loopVarSym.isMutable = true;

    loopVarSym.isFunction = false;

    loopVarSym.isParam = false;

    symtab.insert(loopVar, loopVarSym);



    // 处理 range 或迭代Expr

    auto& rangeOrExpr = node->children[3];

    std::string startVal, endVal;

    bool isRange = false;



    if (rangeOrExpr->type == ASTNodeType::EXPRESSION &&

        rangeOrExpr->value == "Range") {

        // Range: [startExpr, DOTDOT, endExpr]

        isRange = true;

        startVal = genExpression(rangeOrExpr->children[0]);

        endVal = genExpression(rangeOrExpr->children[2]);

    } else {

        startVal = "0";

        endVal = genExpression(rangeOrExpr);

    }



    // 初始化: i = start

    ir.comment("for 循环: " + loopVar);

    ir.emit(IROp::ASSIGN, startVal, "", loopVar);



    std::string beginLabel = genUniqueLabel("for");

    std::string endLabel = genUniqueLabel("for_end");

    std::string continueLabel = genUniqueLabel("for_cont");



    LoopLabels labels;

    labels.startLabel = beginLabel;

    labels.endLabel = endLabel;

    labels.continueLabel = continueLabel;

    loopStack.push(labels);



    // 条件检查

    ir.emitLabel(beginLabel);

    if (isRange) {

        std::string cond = ir.newTemp();

        ir.emit(IROp::LT, loopVar, endVal, cond);

        ir.emit(IROp::JZ, cond, endLabel);

    } else {

        // 非 range for，跳过条件检查

    }



    // 循环体

    genStatementBlock(node->children[4]);



    // 递增: i = i + 1

    ir.emitLabel(continueLabel);

    if (isRange) {

        std::string incVal = ir.newTemp();

        ir.emit(IROp::ADD, loopVar, "1", incVal);

        ir.emit(IROp::ASSIGN, incVal, "", loopVar);

    }



    ir.emit(IROp::JMP, beginLabel);

    ir.emitLabel(endLabel);

    ir.comment("for 循环结束");



    loopStack.pop();

}



void IRGenerator::genLoopStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::LOOP_STATEMENT) return;



    // LOOP_STATEMENT children: [KEYWORD_LOOP, StatementBlock]

    std::string beginLabel = genUniqueLabel("loop");

    std::string endLabel = genUniqueLabel("loop_end");



    LoopLabels labels;

    labels.startLabel = beginLabel;

    labels.endLabel = endLabel;

    labels.continueLabel = beginLabel;

    loopStack.push(labels);



    ir.comment("loop 循环开始");

    ir.emitLabel(beginLabel);

    genStatementBlock(node->children[1]);

    ir.emit(IROp::JMP, beginLabel);

    ir.emitLabel(endLabel);

    ir.comment("loop 循环结束");



    loopStack.pop();

}



void IRGenerator::genBreakStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::BREAK_STATEMENT) return;



    // BREAK_STATEMENT children: [KEYWORD_BREAK, (Expression)?]

    // 如果有Expr（break value），先计算

    if (node->children.size() >= 2) {

        std::string breakVal = genExpression(node->children[1]);

        if (!breakValueTemp.empty()) {

            ir.emit(IROp::ASSIGN, breakVal, "", breakValueTemp);

        }

    }



    if (!loopStack.empty()) {

        ir.comment("break 跳出");

        ir.emit(IROp::JMP, loopStack.top().endLabel);

    }

}



void IRGenerator::genContinueStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::CONTINUE_STATEMENT) return;



    if (!loopStack.empty()) {

        ir.comment("continue 继续");

        ir.emit(IROp::JMP, loopStack.top().continueLabel);

    }

}



void IRGenerator::genReturnStatement(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::RETURN_STATEMENT) return;



    // RETURN_STATEMENT children: [KEYWORD_RETURN, (Expression)?, SEMICOLON]

    bool hasValue = false;

    for (const auto& child : node->children) {

        if (child->type == ASTNodeType::SEMICOLON ||

            child->type == ASTNodeType::KEYWORD_RETURN) {

            continue;

        }

        // Expr

        std::string val = genExpression(child);

        ir.comment("return 返回");

        ir.emit(IROp::RET, val);

        hasValue = true;

        break;

    }



    if (!hasValue) {

        ir.comment("return 返回");

        ir.emit(IROp::RET_VOID);

    }

}



//==========================================================================

// Array

//==========================================================================



std::string IRGenerator::genArrayExpression(std::shared_ptr<ASTNode> node) {

    if (!node || node->type != ASTNodeType::ARRAY_EXPRESSION) return "0";



    // ARRAY_EXPRESSION children: [LBRACKET, expr, (COMMA, expr)*, RBRACKET]

    // 简化处理：收集所有元素

    std::vector<std::string> elements;

    for (const auto& child : node->children) {

        if (child->type == ASTNodeType::LBRACKET ||

            child->type == ASTNodeType::RBRACKET ||

            child->type == ASTNodeType::COMMA) {

            continue;

        }

        elements.push_back(genExpression(child));

    }



    // Array字面量，创建一个临时Var保存第一个元素

    if (!elements.empty()) {

        std::string temp = ir.newTemp();

        ir.emit(IROp::ASSIGN, elements[0], "", temp);

        return temp;

    }

    return "0";

}

