#include "semantic_analyzer.h"

//==========================================================================
// 辅助方法
//==========================================================================

int SemanticAnalyzer::parseIntValue(std::shared_ptr<ASTNode> node) {
    if (node && (node->type == ASTNodeType::NUMBER || node->type == ASTNodeType::NUMBER_EXPR)) {
        return std::stoi(node->value);
    }
    return 0;
}

std::string SemanticAnalyzer::getIdentifierName(std::shared_ptr<ASTNode> node) {
    if (node && (node->type == ASTNodeType::IDENTIFIER ||
        node->type == ASTNodeType::IDENTIFIER_EXPR)) {
        return node->value;
    }
    return "";
}

VarType SemanticAnalyzer::astTypeToVarType(std::shared_ptr<ASTNode> typeNode) {
    if (!typeNode || typeNode->type != ASTNodeType::TYPE_SPECIFIER) {
        return VarType::UNKNOWN;
    }

    if (typeNode->value == "i32") {
        return VarType::I32;
    }

    // 引用类型 &i32 或 &mut i32
    if (!typeNode->children.empty() && typeNode->children[0]->type == ASTNodeType::OP_AND) {
        for (const auto& child : typeNode->children) {
            if (child->type == ASTNodeType::KEYWORD_MUT) {
                return VarType::MUT_REF;
            }
        }
        return VarType::REF;
    }

    // 数组类型 [i32; n]
    if (typeNode->value == "Array") {
        return VarType::ARRAY;
    }

    // 元组类型 (i32, i32)
    if (typeNode->value == "Tuple") {
        return VarType::TUPLE;
    }

    return VarType::UNKNOWN;
}

int SemanticAnalyzer::getNodeLine(std::shared_ptr<ASTNode> node) {
    // ASTNode 没有直接存储行号信息，返回 -1 表示未知
    // 如果未来 ASTNode 增加了位置信息，可在此获取
    (void)node;
    return -1;
}

int SemanticAnalyzer::getNodeColumn(std::shared_ptr<ASTNode> node) {
    (void)node;
    return -1;
}

//==========================================================================
// 顶层入口
//==========================================================================

void SemanticAnalyzer::analyze(std::shared_ptr<ASTNode> ast) {
    if (!ast || ast->type != ASTNodeType::PROGRAM) return;

    // 第一遍：注册所有函数到全局符号表（支持前向引用）
    for (const auto& child : ast->children) {
        if (child->type == ASTNodeType::FUNCTION_DECLARATION) {
            auto funcHead = child->children[0];  // FUNCTION_HEAD
            std::string funcName;
            std::vector<std::pair<std::string, VarType>> params;
            bool hasReturnType;
            VarType returnType;
            checkFunctionHead(funcHead, funcName, params, hasReturnType, returnType);

            // 检查重复函数定义
            if (symtab.lookupGlobal(funcName)) {
                reporter.error(SemErrorType::DUPLICATE_FUNCTION,
                    "Duplicate function definition: '" + funcName + "'",
                    getNodeLine(funcHead), getNodeColumn(funcHead));
                continue;
            }

            Symbol funcSym;
            funcSym.name = funcName;
            funcSym.isFunction = true;
            funcSym.isInitialized = true;
            funcSym.paramTypes.clear();
            funcSym.paramNames.clear();
            for (const auto& p : params) {
                funcSym.paramTypes.push_back(p.second);
                funcSym.paramNames.push_back(p.first);
            }
            funcSym.hasReturnType = hasReturnType;
            funcSym.returnType = returnType;
            funcSym.declLine = getNodeLine(funcHead);
            funcSym.declColumn = getNodeColumn(funcHead);
            symtab.insertGlobal(funcName, funcSym);
        }
    }

    // 第二遍：逐个检查函数体
    for (const auto& child : ast->children) {
        if (child->type == ASTNodeType::FUNCTION_DECLARATION) {
            checkFunctionDeclaration(child);
        }
    }
}

//==========================================================================
// 函数声明检查
//==========================================================================

void SemanticAnalyzer::checkFunctionDeclaration(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::FUNCTION_DECLARATION) return;

    auto funcHead = node->children[0];
    auto stmtBlock = node->children[1];

    std::string funcName;
    std::vector<std::pair<std::string, VarType>> params;
    bool hasReturnType;
    VarType returnType;

    checkFunctionHead(funcHead, funcName, params, hasReturnType, returnType);

    // 设置当前上下文
    currentFunc = funcName;
    currentFuncReturnType = returnType;
    currentFuncHasReturnType = hasReturnType;
    currentFuncHasExplicitReturn = false;

    // 进入函数作用域
    symtab.enterScope();

    // 注册参数到符号表
    for (const auto& p : params) {
        Symbol paramSym;
        paramSym.name = p.first;
        paramSym.type = p.second;
        paramSym.isMutable = true;   // 参数默认可变
        paramSym.isParam = true;
        paramSym.isFunction = false;
        paramSym.isInitialized = true;  // 参数视为已初始化
        paramSym.declLine = getNodeLine(funcHead);
        paramSym.declColumn = getNodeColumn(funcHead);

        if (!symtab.insert(p.first, paramSym)) {
            reporter.error(SemErrorType::REDECLARED_VARIABLE,
                "Parameter '" + p.first + "' redeclared in function '" + funcName + "'",
                getNodeLine(funcHead), getNodeColumn(funcHead));
        }
    }

    // 清空当前函数已初始化集合
    initializedInFunc.clear();

    // 检查函数体
    checkStatementBlock(stmtBlock);

    // 检查返回类型
    if (hasReturnType && !currentFuncHasExplicitReturn) {
        reporter.error(SemErrorType::MISSING_RETURN,
            "Function '" + funcName + "' has return type '" +
            varTypeToString(returnType) + "' but no return statement found",
            getNodeLine(funcHead), getNodeColumn(funcHead));
    }

    // 离开函数作用域
    symtab.exitScope();

    currentFunc = "";
    currentFuncHasReturnType = false;
    currentFuncHasExplicitReturn = false;
}

void SemanticAnalyzer::checkFunctionHead(std::shared_ptr<ASTNode> node,
    std::string& funcName,
    std::vector<std::pair<std::string, VarType>>& params,
    bool& hasReturnType, VarType& returnType) {

    if (!node || node->type != ASTNodeType::FUNCTION_HEAD) return;

    funcName = getIdentifierName(node->children[1]);
    params.clear();
    hasReturnType = false;
    returnType = VarType::UNKNOWN;

    for (size_t i = 2; i < node->children.size(); i++) {
        auto& child = node->children[i];
        if (child->type == ASTNodeType::PARAM_LIST) {
            checkParamList(child, params);
        } else if (child->type == ASTNodeType::ARROW) {
            hasReturnType = true;
            if (i + 1 < node->children.size()) {
                returnType = astTypeToVarType(node->children[i + 1]);
            }
        }
    }
}

void SemanticAnalyzer::checkParamList(std::shared_ptr<ASTNode> node,
    std::vector<std::pair<std::string, VarType>>& params) {
    if (!node || node->type != ASTNodeType::PARAM_LIST) return;

    for (const auto& child : node->children) {
        if (child->type == ASTNodeType::PARAM) {
            params.push_back(checkParam(child));
        }
    }
}

std::pair<std::string, VarType> SemanticAnalyzer::checkParam(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::PARAM)
        return { "", VarType::UNKNOWN };

    std::string paramName;
    VarType paramType = VarType::UNKNOWN;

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
// 语句块检查
//==========================================================================

void SemanticAnalyzer::checkStatementBlock(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::STATEMENT_BLOCK) return;

    for (const auto& child : node->children) {
        // 跳过括号和分号
        if (child->type == ASTNodeType::LBRACE ||
            child->type == ASTNodeType::RBRACE ||
            child->type == ASTNodeType::SEMICOLON ||
            child->type == ASTNodeType::EMPTY) {
            continue;
        }

        if (child->type == ASTNodeType::STATEMENT) {
            for (const auto& sub : child->children) {
                // 分发到具体的语句检查
                switch (sub->type) {
                case ASTNodeType::RETURN_STATEMENT:
                    checkReturnStatement(sub);
                    break;
                case ASTNodeType::VARIABLE_DECLARATION_STATEMENT:
                    checkVariableDeclarationStatement(sub);
                    break;
                case ASTNodeType::ASSIGNMENT_STATEMENT:
                    checkAssignmentStatement(sub);
                    break;
                case ASTNodeType::IF_STATEMENT:
                    checkIfStatement(sub);
                    break;
                case ASTNodeType::WHILE_STATEMENT:
                    checkWhileStatement(sub);
                    break;
                case ASTNodeType::FOR_STATEMENT:
                    checkForStatement(sub);
                    break;
                case ASTNodeType::LOOP_STATEMENT:
                    checkLoopStatement(sub);
                    break;
                case ASTNodeType::BREAK_STATEMENT:
                    checkBreakStatement(sub);
                    break;
                case ASTNodeType::CONTINUE_STATEMENT:
                    checkContinueStatement(sub);
                    break;
                case ASTNodeType::SEMICOLON:
                case ASTNodeType::EMPTY:
                    break;
                default:
                    // 表达式语句，检查表达式
                    checkExpression(sub);
                    break;
                }
            }
        } else {
            // 直接处理非STATEMENT包裹的节点
            switch (child->type) {
            case ASTNodeType::RETURN_STATEMENT:
                checkReturnStatement(child);
                break;
            case ASTNodeType::VARIABLE_DECLARATION_STATEMENT:
                checkVariableDeclarationStatement(child);
                break;
            case ASTNodeType::ASSIGNMENT_STATEMENT:
                checkAssignmentStatement(child);
                break;
            case ASTNodeType::IF_STATEMENT:
                checkIfStatement(child);
                break;
            case ASTNodeType::WHILE_STATEMENT:
                checkWhileStatement(child);
                break;
            case ASTNodeType::FOR_STATEMENT:
                checkForStatement(child);
                break;
            case ASTNodeType::LOOP_STATEMENT:
                checkLoopStatement(child);
                break;
            case ASTNodeType::BREAK_STATEMENT:
                checkBreakStatement(child);
                break;
            case ASTNodeType::CONTINUE_STATEMENT:
                checkContinueStatement(child);
                break;
            default:
                checkExpression(child);
                break;
            }
        }
    }
}

//==========================================================================
// 变量声明检查
//==========================================================================

void SemanticAnalyzer::checkVariableDeclarationStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::VARIABLE_DECLARATION_STATEMENT) return;

    // VARIABLE_DECLARATION_STATEMENT children:
    //   [KEYWORD_LET, VARIABLE_DECLARATION, (OP_ASSIGN, Expression)?, SEMICOLON]

    auto varDecl = node->children[1];  // VARIABLE_DECLARATION

    std::string varName;
    bool isMutable = false;
    VarType varType = VarType::UNKNOWN;

    // 提取变量信息
    for (const auto& child : varDecl->children) {
        if (child->type == ASTNodeType::IDENTIFIER) {
            varName = child->value;
        } else if (child->type == ASTNodeType::VARIABLE_ATTRIBUTE) {
            isMutable = (child->value == "mut");
        } else if (child->type == ASTNodeType::TYPE_SPECIFIER) {
            varType = astTypeToVarType(child);
        }
    }

    if (varName.empty()) return;

    // 检查当前作用域是否已存在同名变量
    if (symtab.lookupLocal(varName)) {
        reporter.error(SemErrorType::REDECLARED_VARIABLE,
            "Variable '" + varName + "' already declared in this scope",
            getNodeLine(node), getNodeColumn(node));
        return;
    }

    // 查找是否有初始化表达式
    bool hasInit = false;
    VarType initType = VarType::UNKNOWN;
    for (size_t i = 0; i < node->children.size(); i++) {
        if (node->children[i]->type == ASTNodeType::OP_ASSIGN) {
            hasInit = true;
            if (i + 1 < node->children.size()) {
                initType = checkExpression(node->children[i + 1]);
            }
            break;
        }
    }

    // 如果指定了类型且有初始化，检查类型兼容性
    if (hasInit && varType != VarType::UNKNOWN && initType != VarType::UNKNOWN) {
        if (!typesCompatible(varType, initType)) {
            reporter.error(SemErrorType::TYPE_MISMATCH,
                "Type mismatch in declaration of '" + varName +
                "': declared as " + varTypeToString(varType) +
                " but initialized with " + varTypeToString(initType),
                getNodeLine(node), getNodeColumn(node));
        }
    }

    // 推导类型（无显式类型时从初始化推导）
    if (varType == VarType::UNKNOWN && hasInit) {
        varType = initType;
    }

    // 注册到符号表
    Symbol varSym;
    varSym.name = varName;
    varSym.type = varType;
    varSym.isMutable = isMutable;
    varSym.isFunction = false;
    varSym.isParam = false;
    varSym.isInitialized = hasInit;
    varSym.declLine = getNodeLine(node);
    varSym.declColumn = getNodeColumn(node);
    symtab.insert(varName, varSym);

    if (hasInit) {
        initializedInFunc.insert(varName);
    }
}

//==========================================================================
// 赋值语句检查
//==========================================================================

void SemanticAnalyzer::checkAssignmentStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::ASSIGNMENT_STATEMENT) return;

    // ASSIGNMENT_STATEMENT children: [LVALUE, OP_ASSIGN, Expression, SEMICOLON]
    auto lvalue = node->children[0];
    auto expr = node->children[2];  // children[1] 是 OP_ASSIGN

    // 检查左值（写入模式）
    checkLValue(lvalue, true);

    // 检查右值表达式
    VarType rhsType = checkExpression(expr);

    // 获取左值变量的类型，检查赋值兼容性
    if (lvalue && lvalue->type == ASTNodeType::LVALUE && !lvalue->children.empty()) {
        auto& first = lvalue->children[0];
        if (first->type == ASTNodeType::IDENTIFIER_EXPR) {
            std::string varName = first->value;
            Symbol* sym = symtab.lookup(varName);

            if (sym) {
                // 检查可变性
                if (!sym->isMutable) {
                    reporter.error(SemErrorType::NOT_MUTABLE,
                        "Cannot assign to immutable variable '" + varName + "'",
                        getNodeLine(node), getNodeColumn(node));
                }

                // 标记为已赋值（初始化）
                sym->isInitialized = true;
                initializedInFunc.insert(varName);

                // 检查类型兼容性
                if (sym->type != VarType::UNKNOWN && rhsType != VarType::UNKNOWN) {
                    if (!typesCompatible(sym->type, rhsType)) {
                        reporter.error(SemErrorType::TYPE_MISMATCH,
                            "Type mismatch: cannot assign " + varTypeToString(rhsType) +
                            " to variable '" + varName + "' of type " +
                            varTypeToString(sym->type),
                            getNodeLine(node), getNodeColumn(node));
                    }
                }
            }
        }
    }
}

//==========================================================================
// 左值检查
//==========================================================================

VarType SemanticAnalyzer::checkLValue(std::shared_ptr<ASTNode> lvalueNode,
                                       bool isWrite,
                                       const std::string& varName) {
    if (!lvalueNode || lvalueNode->type != ASTNodeType::LVALUE) return VarType::UNKNOWN;
    if (lvalueNode->children.empty()) return VarType::UNKNOWN;

    auto& first = lvalueNode->children[0];

    if (first->type == ASTNodeType::IDENTIFIER_EXPR) {
        std::string baseVar = first->value;

        // 检查变量是否声明
        Symbol* sym = symtab.lookup(baseVar);
        if (!sym) {
            reporter.error(SemErrorType::UNDECLARED_VARIABLE,
                "Use of undeclared variable '" + baseVar + "'",
                getNodeLine(lvalueNode), getNodeColumn(lvalueNode));
            return VarType::UNKNOWN;
        }

        if (isWrite) {
            // 写入时检查可变性（在 checkAssignmentStatement 中已做）
            sym->isInitialized = true;
            initializedInFunc.insert(baseVar);
        } else {
            // 读取时检查是否已初始化
            if (!sym->isInitialized && !sym->isParam &&
                initializedInFunc.find(baseVar) == initializedInFunc.end()) {
                reporter.warning(SemErrorType::UNINITIALIZED_VARIABLE,
                    "Variable '" + baseVar + "' may be used before initialization",
                    getNodeLine(lvalueNode), getNodeColumn(lvalueNode));
            }
        }

        // 检查是否有下标或字段访问
        bool hasSubscript = false;
        for (size_t i = 1; i < lvalueNode->children.size(); i++) {
            if (lvalueNode->children[i]->type == ASTNodeType::LBRACKET) {
                hasSubscript = true;
                // 检查索引表达式
                if (i + 1 < lvalueNode->children.size()) {
                    checkExpression(lvalueNode->children[i + 1]);
                }
                // 检查是否为数组类型
                if (sym && sym->type != VarType::ARRAY && sym->type != VarType::UNKNOWN) {
                    reporter.error(SemErrorType::TYPE_MISMATCH,
                        "Cannot index non-array variable '" + baseVar + "' of type " +
                        varTypeToString(sym->type),
                        getNodeLine(lvalueNode), getNodeColumn(lvalueNode));
                }
            } else if (lvalueNode->children[i]->type == ASTNodeType::DOT) {
                // 元组字段访问
                if (sym && sym->type != VarType::TUPLE && sym->type != VarType::UNKNOWN) {
                    reporter.error(SemErrorType::TYPE_MISMATCH,
                        "Cannot access field of non-tuple variable '" + baseVar +
                        "' of type " + varTypeToString(sym->type),
                        getNodeLine(lvalueNode), getNodeColumn(lvalueNode));
                }
            }
        }

        return sym ? sym->type : VarType::UNKNOWN;

    } else if (first->type == ASTNodeType::DEREF) {
        // *ptr 左值
        if (lvalueNode->children.size() >= 2) {
            VarType innerType = checkLValue(lvalueNode->children[1], isWrite);
            // 解引用左值，innerType 应为 REF 或 MUT_REF 类型
            // 实际返回 I32（解引用后的类型）
            return VarType::I32;
        }
    } else if (first->type == ASTNodeType::OP_AND) {
        // &mut var 左值
        size_t lvIdx = (lvalueNode->children.size() >= 3 &&
            lvalueNode->children[1]->type == ASTNodeType::KEYWORD_MUT) ? 2 : 1;
        if (lvIdx < lvalueNode->children.size()) {
            return checkLValue(lvalueNode->children[lvIdx], isWrite);
        }
    }

    return VarType::UNKNOWN;
}

//==========================================================================
// 表达式检查（返回表达式的类型）
//==========================================================================

VarType SemanticAnalyzer::checkExpression(std::shared_ptr<ASTNode> node) {
    if (!node) return VarType::UNKNOWN;

    switch (node->type) {
    case ASTNodeType::NUMBER:
    case ASTNodeType::NUMBER_EXPR:
        return VarType::I32;

    case ASTNodeType::IDENTIFIER:
    case ASTNodeType::IDENTIFIER_EXPR: {
        // 检查变量是否声明
        std::string varName = node->value;
        Symbol* sym = symtab.lookup(varName);
        if (!sym) {
            reporter.error(SemErrorType::UNDECLARED_VARIABLE,
                "Use of undeclared variable '" + varName + "'",
                getNodeLine(node), getNodeColumn(node));
            return VarType::UNKNOWN;
        }
        // 检查是否初始化
        if (!sym->isInitialized && !sym->isParam &&
            initializedInFunc.find(varName) == initializedInFunc.end()) {
            reporter.warning(SemErrorType::UNINITIALIZED_VARIABLE,
                "Variable '" + varName + "' may be used before initialization",
                getNodeLine(node), getNodeColumn(node));
        }
        return sym->type;
    }

    case ASTNodeType::ADDITIVE_EXPRESSION:
        return checkAdditiveExpression(node);

    case ASTNodeType::TERM:
        return checkTerm(node);

    case ASTNodeType::COMPARISON_EXPR:
        return checkComparisonExpr(node);

    case ASTNodeType::CALL_EXPRESSION:
        return checkCallExpression(node);

    case ASTNodeType::FACTOR:
        return checkFactor(node);

    case ASTNodeType::DEREF:
        return checkFactor(node);

    case ASTNodeType::REFERENCE_EXPR:
        return checkFactor(node);

    case ASTNodeType::ARRAY_EXPRESSION:
        return checkArrayExpression(node);

    case ASTNodeType::EXPRESSION:
        // 可能是 Range 或其他包裹表达式
        if (!node->children.empty()) {
            return checkExpression(node->children[0]);
        }
        return VarType::UNKNOWN;

    case ASTNodeType::IF_STATEMENT:
        // if 作为表达式
        return checkFactor(node);

    case ASTNodeType::LOOP_STATEMENT:
        // loop 作为表达式
        return checkFactor(node);

    case ASTNodeType::STATEMENT_BLOCK: {
        // 块表达式，返回最后一个表达式的类型
        VarType lastType = VarType::UNKNOWN;
        for (const auto& child : node->children) {
            if (child->type != ASTNodeType::LBRACE &&
                child->type != ASTNodeType::RBRACE &&
                child->type != ASTNodeType::SEMICOLON &&
                child->type != ASTNodeType::EMPTY) {
                if (child->type == ASTNodeType::STATEMENT) {
                    for (const auto& sub : child->children) {
                        VarType t = checkExpression(sub);
                        if (t != VarType::UNKNOWN) lastType = t;
                    }
                } else {
                    VarType t = checkExpression(child);
                    if (t != VarType::UNKNOWN) lastType = t;
                }
            }
        }
        return lastType;
    }

    case ASTNodeType::EMPTY:
        return VarType::UNKNOWN;

    case ASTNodeType::LVALUE:
        // 左值作为表达式（读模式）
        return checkLValue(node, false);

    case ASTNodeType::STATEMENT:
        if (!node->children.empty()) {
            return checkExpression(node->children[0]);
        }
        return VarType::UNKNOWN;

    default:
        if (!node->children.empty()) {
            return checkExpression(node->children[0]);
        }
        return VarType::UNKNOWN;
    }
}

VarType SemanticAnalyzer::checkAdditiveExpression(std::shared_ptr<ASTNode> node) {
    if (!node) return VarType::UNKNOWN;

    if (node->type == ASTNodeType::ADDITIVE_EXPRESSION &&
        node->children.size() >= 3) {
        VarType left = checkExpression(node->children[0]);
        VarType right = checkExpression(node->children[2]);

        // 检查操作数类型
        if (left != VarType::UNKNOWN && left != VarType::I32) {
            reporter.error(SemErrorType::TYPE_MISMATCH,
                "Invalid operand type " + varTypeToString(left) +
                " in arithmetic expression (expected i32)",
                getNodeLine(node), getNodeColumn(node));
        }
        if (right != VarType::UNKNOWN && right != VarType::I32) {
            reporter.error(SemErrorType::TYPE_MISMATCH,
                "Invalid operand type " + varTypeToString(right) +
                " in arithmetic expression (expected i32)",
                getNodeLine(node), getNodeColumn(node));
        }

        return VarType::I32;
    }

    return checkExpression(node);
}

VarType SemanticAnalyzer::checkTerm(std::shared_ptr<ASTNode> node) {
    if (!node) return VarType::UNKNOWN;

    if (node->type == ASTNodeType::TERM && node->children.size() >= 3) {
        VarType left = checkExpression(node->children[0]);
        VarType right = checkExpression(node->children[2]);

        // 检查操作数类型
        if (left != VarType::UNKNOWN && left != VarType::I32) {
            reporter.error(SemErrorType::TYPE_MISMATCH,
                "Invalid operand type " + varTypeToString(left) +
                " in multiplicative expression (expected i32)",
                getNodeLine(node), getNodeColumn(node));
        }
        if (right != VarType::UNKNOWN && right != VarType::I32) {
            reporter.error(SemErrorType::TYPE_MISMATCH,
                "Invalid operand type " + varTypeToString(right) +
                " in multiplicative expression (expected i32)",
                getNodeLine(node), getNodeColumn(node));
        }

        // 除零检查
        auto& opNode = node->children[1];
        if (opNode->type == ASTNodeType::OP_DIV) {
            if (node->children[2]->type == ASTNodeType::NUMBER_EXPR ||
                node->children[2]->type == ASTNodeType::NUMBER) {
                try {
                    int val = std::stoi(node->children[2]->value);
                    if (val == 0) {
                        reporter.warning(SemErrorType::DIVISION_BY_ZERO,
                            "Division by zero detected",
                            getNodeLine(node), getNodeColumn(node));
                    }
                } catch (...) {}
            }
        }

        return VarType::I32;
    }

    return checkExpression(node);
}

VarType SemanticAnalyzer::checkComparisonExpr(std::shared_ptr<ASTNode> node) {
    if (!node) return VarType::UNKNOWN;

    if (node->type == ASTNodeType::COMPARISON_EXPR && node->children.size() >= 3) {
        checkExpression(node->children[0]);
        checkExpression(node->children[2]);
        return VarType::I32;  // 比较结果总是 i32（布尔用i32表示）
    }

    return checkExpression(node);
}

VarType SemanticAnalyzer::checkFactor(std::shared_ptr<ASTNode> node) {
    if (!node) return VarType::UNKNOWN;

    switch (node->type) {
    case ASTNodeType::NUMBER_EXPR:
    case ASTNodeType::NUMBER:
        return VarType::I32;

    case ASTNodeType::IDENTIFIER_EXPR:
    case ASTNodeType::IDENTIFIER: {
        std::string varName = node->value;
        Symbol* sym = symtab.lookup(varName);
        if (!sym) {
            reporter.error(SemErrorType::UNDECLARED_VARIABLE,
                "Use of undeclared variable '" + varName + "'",
                getNodeLine(node), getNodeColumn(node));
            return VarType::UNKNOWN;
        }
        if (!sym->isInitialized && !sym->isParam &&
            initializedInFunc.find(varName) == initializedInFunc.end()) {
            reporter.warning(SemErrorType::UNINITIALIZED_VARIABLE,
                "Variable '" + varName + "' may be used before initialization",
                getNodeLine(node), getNodeColumn(node));
        }
        return sym->type;
    }

    case ASTNodeType::CALL_EXPRESSION:
        return checkCallExpression(node);

    case ASTNodeType::DEREF: {
        // *ptr - 解引用
        if (!node->children.empty()) {
            VarType innerType = checkFactor(node->children[0]);
            // 解引用 REF 或 MUT_REF 得到 I32
            if (innerType != VarType::REF && innerType != VarType::MUT_REF &&
                innerType != VarType::UNKNOWN) {
                reporter.error(SemErrorType::INVALID_DEREF,
                    "Cannot dereference non-reference type " +
                    varTypeToString(innerType) + " (use * only on &i32 or &mut i32)",
                    getNodeLine(node), getNodeColumn(node));
            }
            return VarType::I32;
        }
        return VarType::UNKNOWN;
    }

    case ASTNodeType::REFERENCE_EXPR: {
        // &var 或 &mut var - 取引用
        bool isMut = false;
        std::string innerVarName;
        for (const auto& child : node->children) {
            if (child->type == ASTNodeType::KEYWORD_MUT) {
                isMut = true;
            } else if (child->type != ASTNodeType::OP_AND) {
                if (child->type == ASTNodeType::IDENTIFIER ||
                    child->type == ASTNodeType::IDENTIFIER_EXPR) {
                    innerVarName = child->value;
                }
                checkFactor(child);
            }
        }

        // 检查 &mut 引用的变量是否是 mut
        if (isMut && !innerVarName.empty()) {
            Symbol* sym = symtab.lookup(innerVarName);
            if (sym && !sym->isMutable) {
                reporter.error(SemErrorType::BIND_IMMUTABLE_TO_MUT,
                    "Cannot borrow immutable variable '" + innerVarName +
                    "' as mutable",
                    getNodeLine(node), getNodeColumn(node));
            }
        }

        return isMut ? VarType::MUT_REF : VarType::REF;
    }

    case ASTNodeType::FACTOR: {
        // FACTOR 是包裹节点（ParenExpr, Tuple, ArrElem, TupElem）
        VarType result = VarType::UNKNOWN;
        for (const auto& child : node->children) {
            if (child->type == ASTNodeType::LPAREN ||
                child->type == ASTNodeType::RPAREN ||
                child->type == ASTNodeType::LBRACKET ||
                child->type == ASTNodeType::RBRACKET ||
                child->type == ASTNodeType::COMMA ||
                child->type == ASTNodeType::DOT) {
                continue;
            }
            result = checkFactor(child);
        }
        return result;
    }

    case ASTNodeType::ADDITIVE_EXPRESSION:
        return checkAdditiveExpression(node);

    case ASTNodeType::TERM:
        return checkTerm(node);

    case ASTNodeType::COMPARISON_EXPR:
        return checkComparisonExpr(node);

    case ASTNodeType::IF_STATEMENT: {
        // if 作为表达式
        checkExpression(node->children[1]);  // condition

        VarType thenType = VarType::UNKNOWN;
        VarType elseType = VarType::UNKNOWN;

        auto& thenNode = node->children[2];
        if (thenNode->type == ASTNodeType::STATEMENT_BLOCK) {
            // 遍历语句块获取最后一个表达式类型
            (void)checkExpression(thenNode);
            thenType = VarType::I32;  // 简化处理
        } else {
            thenType = checkExpression(thenNode);
        }

        if (node->children.size() >= 5) {
            auto& elseNode = node->children[4];
            if (elseNode->type == ASTNodeType::STATEMENT_BLOCK) {
                (void)checkExpression(elseNode);
                elseType = VarType::I32;
            } else {
                elseType = checkExpression(elseNode);
            }
        }

        // 检查两个分支类型一致
        if (thenType != VarType::UNKNOWN && elseType != VarType::UNKNOWN) {
            if (!typesCompatible(thenType, elseType) &&
                !typesCompatible(elseType, thenType)) {
                reporter.error(SemErrorType::TYPE_MISMATCH,
                    "if-else branches have incompatible types: " +
                    varTypeToString(thenType) + " and " + varTypeToString(elseType),
                    getNodeLine(node), getNodeColumn(node));
            }
        }

        return thenType;
    }

    case ASTNodeType::LOOP_STATEMENT: {
        // loop 作为表达式
        LoopContext ctx;
        ctx.isLoop = true;
        loopStack.push(ctx);

        checkStatementBlock(node->children[1]);

        loopStack.pop();
        return VarType::I32;
    }

    case ASTNodeType::ARRAY_EXPRESSION:
        return checkArrayExpression(node);

    case ASTNodeType::EMPTY:
        return VarType::UNKNOWN;

    case ASTNodeType::LVALUE:
        // 左值作为表达式（读模式）
        return checkLValue(node, false);

    default:
        if (!node->children.empty()) {
            return checkFactor(node->children[0]);
        }
        return VarType::UNKNOWN;
    }
}

//==========================================================================
// 函数调用检查
//==========================================================================

VarType SemanticAnalyzer::checkCallExpression(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::CALL_EXPRESSION) return VarType::UNKNOWN;

    std::string funcName = getIdentifierName(node->children[0]);

    // 检查函数是否声明
    Symbol* funcSym = symtab.lookupGlobal(funcName);
    if (!funcSym || !funcSym->isFunction) {
        reporter.error(SemErrorType::UNDECLARED_FUNCTION,
            "Call to undeclared function '" + funcName + "'",
            getNodeLine(node), getNodeColumn(node));
        return VarType::UNKNOWN;
    }

    // 收集实参并检查类型
    std::vector<VarType> argTypes;
    for (size_t i = 2; i < node->children.size(); i++) {
        if (node->children[i]->type == ASTNodeType::ARG_LIST) {
            for (const auto& argChild : node->children[i]->children) {
                if (argChild->type != ASTNodeType::COMMA) {
                    argTypes.push_back(checkExpression(argChild));
                }
            }
        } else if (node->children[i]->type == ASTNodeType::RPAREN) {
            break;
        } else if (node->children[i]->type == ASTNodeType::LPAREN) {
            continue;
        }
    }

    // 检查参数数量
    if (argTypes.size() != funcSym->paramTypes.size()) {
        reporter.error(SemErrorType::WRONG_ARG_COUNT,
            "Function '" + funcName + "' expects " +
            std::to_string(funcSym->paramTypes.size()) +
            " argument(s), but " + std::to_string(argTypes.size()) +
            " were provided",
            getNodeLine(node), getNodeColumn(node));
    } else {
        // 检查参数类型
        for (size_t i = 0; i < argTypes.size() && i < funcSym->paramTypes.size(); i++) {
            if (argTypes[i] != VarType::UNKNOWN &&
                funcSym->paramTypes[i] != VarType::UNKNOWN) {
                if (!typesCompatible(funcSym->paramTypes[i], argTypes[i])) {
                    reporter.error(SemErrorType::TYPE_MISMATCH,
                        "Function '" + funcName + "' parameter " +
                        std::to_string(i + 1) + " ('" +
                        funcSym->paramNames[i] + "') expects " +
                        varTypeToString(funcSym->paramTypes[i]) +
                        " but got " + varTypeToString(argTypes[i]),
                        getNodeLine(node), getNodeColumn(node));
                }
            }
        }
    }

    return funcSym->hasReturnType ? funcSym->returnType : VarType::UNKNOWN;
}

//==========================================================================
// 控制流检查
//==========================================================================

void SemanticAnalyzer::checkIfStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::IF_STATEMENT) return;

    // 检查条件表达式
    checkExpression(node->children[1]);

    // 检查 then 分支
    auto& thenBlock = node->children[2];
    if (thenBlock->type == ASTNodeType::STATEMENT_BLOCK) {
        checkStatementBlock(thenBlock);
    }

    // 检查 else 分支
    for (size_t i = 3; i < node->children.size(); i++) {
        auto& child = node->children[i];
        if (child->type == ASTNodeType::ELSE_PART) {
            for (size_t j = 1; j < child->children.size(); j++) {
                auto& elseChild = child->children[j];
                if (elseChild->type == ASTNodeType::IF_STATEMENT) {
                    checkIfStatement(elseChild);
                } else if (elseChild->type == ASTNodeType::STATEMENT_BLOCK) {
                    checkStatementBlock(elseChild);
                }
            }
        } else if (child->type == ASTNodeType::KEYWORD_ELSE) {
            if (i + 1 < node->children.size()) {
                auto& elseNode = node->children[i + 1];
                if (elseNode->type == ASTNodeType::STATEMENT_BLOCK) {
                    checkStatementBlock(elseNode);
                } else if (elseNode->type == ASTNodeType::IF_STATEMENT) {
                    checkIfStatement(elseNode);
                }
            }
        }
    }
}

void SemanticAnalyzer::checkWhileStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::WHILE_STATEMENT) return;

    // 检查条件
    checkExpression(node->children[1]);

    // 进入循环上下文
    LoopContext ctx;
    ctx.isLoop = true;
    loopStack.push(ctx);

    // 检查循环体
    checkStatementBlock(node->children[2]);

    loopStack.pop();
}

void SemanticAnalyzer::checkForStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::FOR_STATEMENT) return;

    // 获取循环变量名
    std::string loopVar;
    auto& varDecl = node->children[1];
    for (const auto& child : varDecl->children) {
        if (child->type == ASTNodeType::IDENTIFIER) {
            loopVar = child->value;
        }
    }

    // 注册循环变量（已初始化）
    Symbol loopVarSym;
    loopVarSym.name = loopVar;
    loopVarSym.type = VarType::I32;
    loopVarSym.isMutable = true;
    loopVarSym.isFunction = false;
    loopVarSym.isParam = false;
    loopVarSym.isInitialized = true;
    loopVarSym.declLine = getNodeLine(node);
    loopVarSym.declColumn = getNodeColumn(node);

    if (symtab.lookupLocal(loopVar)) {
        reporter.error(SemErrorType::REDECLARED_VARIABLE,
            "Loop variable '" + loopVar + "' shadows existing declaration",
            getNodeLine(node), getNodeColumn(node));
    }
    symtab.insert(loopVar, loopVarSym);
    initializedInFunc.insert(loopVar);

    // 检查 range 表达式
    auto& rangeOrExpr = node->children[3];
    if (rangeOrExpr->type == ASTNodeType::EXPRESSION &&
        rangeOrExpr->value == "Range") {
        checkExpression(rangeOrExpr->children[0]);
        checkExpression(rangeOrExpr->children[2]);
    } else {
        checkExpression(rangeOrExpr);
    }

    // 进入循环上下文
    LoopContext ctx;
    ctx.isLoop = true;
    loopStack.push(ctx);

    // 检查循环体
    checkStatementBlock(node->children[4]);

    loopStack.pop();
}

void SemanticAnalyzer::checkLoopStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::LOOP_STATEMENT) return;

    LoopContext ctx;
    ctx.isLoop = true;
    loopStack.push(ctx);

    // 检查循环体
    checkStatementBlock(node->children[1]);

    loopStack.pop();
}

void SemanticAnalyzer::checkBreakStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::BREAK_STATEMENT) return;

    // 检查是否在循环内
    if (loopStack.empty()) {
        reporter.error(SemErrorType::BREAK_OUTSIDE_LOOP,
            "'break' statement used outside of a loop",
            getNodeLine(node), getNodeColumn(node));
    }

    // 检查 break value 表达式
    if (node->children.size() >= 2) {
        checkExpression(node->children[1]);
    }
}

void SemanticAnalyzer::checkContinueStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::CONTINUE_STATEMENT) return;

    // 检查是否在循环内
    if (loopStack.empty()) {
        reporter.error(SemErrorType::CONTINUE_OUTSIDE_LOOP,
            "'continue' statement used outside of a loop",
            getNodeLine(node), getNodeColumn(node));
    }
}

void SemanticAnalyzer::checkReturnStatement(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::RETURN_STATEMENT) return;

    currentFuncHasExplicitReturn = true;

    // 检查返回值表达式
    bool hasValue = false;
    VarType returnExprType = VarType::UNKNOWN;
    for (const auto& child : node->children) {
        if (child->type == ASTNodeType::SEMICOLON ||
            child->type == ASTNodeType::KEYWORD_RETURN) {
            continue;
        }
        returnExprType = checkExpression(child);
        hasValue = true;
        break;
    }

    // 检查返回类型匹配
    if (currentFuncHasReturnType) {
        if (!hasValue) {
            reporter.error(SemErrorType::RETURN_TYPE_MISMATCH,
                "Function '" + currentFunc + "' expects return type " +
                varTypeToString(currentFuncReturnType) +
                " but 'return' has no value",
                getNodeLine(node), getNodeColumn(node));
        } else if (returnExprType != VarType::UNKNOWN &&
                   currentFuncReturnType != VarType::UNKNOWN) {
            if (!typesCompatible(currentFuncReturnType, returnExprType)) {
                reporter.error(SemErrorType::RETURN_TYPE_MISMATCH,
                    "Function '" + currentFunc + "' expects return type " +
                    varTypeToString(currentFuncReturnType) +
                    " but returning " + varTypeToString(returnExprType),
                    getNodeLine(node), getNodeColumn(node));
            }
        }
    } else {
        // 没有声明返回类型，但 return 有值
        if (hasValue) {
            reporter.warning(SemErrorType::RETURN_TYPE_MISMATCH,
                "Function '" + currentFunc + "' has no return type but 'return' has a value",
                getNodeLine(node), getNodeColumn(node));
        }
    }
}

//==========================================================================
// 数组表达式检查
//==========================================================================

VarType SemanticAnalyzer::checkArrayExpression(std::shared_ptr<ASTNode> node) {
    if (!node || node->type != ASTNodeType::ARRAY_EXPRESSION) return VarType::UNKNOWN;

    // 检查所有元素
    for (const auto& child : node->children) {
        if (child->type == ASTNodeType::LBRACKET ||
            child->type == ASTNodeType::RBRACKET ||
            child->type == ASTNodeType::COMMA) {
            continue;
        }
        checkExpression(child);
    }

    return VarType::ARRAY;
}
