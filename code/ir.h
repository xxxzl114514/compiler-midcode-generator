#pragma once

#ifndef IR_H

#define IR_H



#include <iostream>

#include <string>

#include <vector>

#include <sstream>

#include <iomanip>



// 四元式Op

enum class IROp {

    // Func

    FUNC_BEGIN,     // Func开始: func_begin, funcName, -, -

    FUNC_END,       // FuncEnd: func_end, funcName, -, -



    // 赋值/运算

    ASSIGN,         // =: assign, src, -, dst

    ADD,            // +: add, op1, op2, result

    SUB,            // -: sub, op1, op2, result

    MUL,            // *: mul, op1, op2, result

    DIV,            // /: div, op1, op2, result



    // 比较

    EQ,             // ==: eq, op1, op2, result

    NE,             // !=: ne, op1, op2, result

    GT,             // >:  gt, op1, op2, result

    GE,             // >=: ge, op1, op2, result

    LT,             // <:  lt, op1, op2, result

    LE,             // <=: le, op1, op2, result



    // 控制流

    LABEL,          // 标签: label, name, -, -

    JMP,            // 无条件跳转: jmp, label, -, -

    JZ,             // 为0跳转: jz, cond, label, -

    JNZ,            // 不为0跳转: jnz, cond, label, -



    // Func调用

    CALL,           // 调用: call, funcName, argCount, result

    PARAM,          // 参数传递: param, arg, -, -

    RET,            // 返回: ret, value, -, -  (value为空则无返回值)

    RET_VOID,       // 无值返回: ret_void, -, -, -



    // 内存操作

    LOAD,           // Array读取: load, base, index, result   result = base[index]

    STORE,          // Array写入: store, base, index, value    base[index] = value

    ADDR,           // 取地址: addr, var, -, result          result = &var

    DEREF,          // 解引用: deref, ptr, -, result         result = *ptr

    DEREF_STORE,    // 解引用赋值: deref_store, ptr, value, -  *ptr = value



    // VarDecl（带初始化）

    DECL,           // Decl: decl, name, initValue, -    name = initValue

    DECL_NOINIT,    // Decl(无初始化): decl_noinit, name, -, -



    // 其他

    NOP,            // 空操作

    COMMENT         // Comment（用于调试）

};



// 四元式

struct Quadruple {

    IROp op;

    std::string arg1;

    std::string arg2;

    std::string result;



    Quadruple(IROp o, const std::string& a1 = "",

        const std::string& a2 = "", const std::string& r = "")

        : op(o), arg1(a1), arg2(a2), result(r) {}



    // 获取Op字符串

    std::string opToString() const {

        switch (op) {

        case IROp::FUNC_BEGIN:  return "函数开始";

        case IROp::FUNC_END:    return "函数结束";

        case IROp::ASSIGN:      return "=";

        case IROp::ADD:         return "+";

        case IROp::SUB:         return "-";

        case IROp::MUL:         return "*";

        case IROp::DIV:         return "/";

        case IROp::EQ:          return "==";

        case IROp::NE:          return "!=";

        case IROp::GT:          return ">";

        case IROp::GE:          return ">=";

        case IROp::LT:          return "<";

        case IROp::LE:          return "<=";

        case IROp::LABEL:       return "标签";

        case IROp::JMP:         return "跳转";

        case IROp::JZ:          return "零跳";

        case IROp::JNZ:         return "非零跳";

        case IROp::CALL:        return "调用";

        case IROp::PARAM:       return "传参";

        case IROp::RET:         return "返回";

        case IROp::RET_VOID:    return "返回";

        case IROp::LOAD:        return "加载";

        case IROp::STORE:       return "存储";

        case IROp::ADDR:        return "取址";

        case IROp::DEREF:       return "解引";

        case IROp::DEREF_STORE: return "解引赋值";

        case IROp::DECL:        return "声明";

        case IROp::DECL_NOINIT: return "声明";

        case IROp::NOP:         return "空操作";

        case IROp::COMMENT:     return "注释";

        default:                return "???";

        }

    }



    // 转换为可读字符串（用于输出）

    std::string toString() const {

        std::stringstream ss;

        switch (op) {

        case IROp::FUNC_BEGIN:

            ss << "函数开始 " << arg1 << ":";

            return ss.str();



        case IROp::FUNC_END:

            ss << "函数结束 " << arg1;

            return ss.str();



        case IROp::LABEL:

            ss << arg1 << ":";

            return ss.str();



        case IROp::ASSIGN:

            ss << result << " = " << arg1;

            return ss.str();



        case IROp::ADD:

        case IROp::SUB:

        case IROp::MUL:

        case IROp::DIV:

            ss << result << " = " << arg1 << "" << opToString() << "" << arg2;

            return ss.str();



        case IROp::EQ:

        case IROp::NE:

        case IROp::GT:

        case IROp::GE:

        case IROp::LT:

        case IROp::LE:

            ss << result << " = " << arg1 << "" << opToString() << "" << arg2;

            return ss.str();



        case IROp::JMP:

            ss << "跳转到 " << arg1;

            return ss.str();



        case IROp::JZ:

            ss << "如果 " << arg1 << " == 0 跳转到 " << arg2;

            return ss.str();



        case IROp::JNZ:

            ss << "如果 " << arg1 << " != 0 跳转到 " << arg2;

            return ss.str();



        case IROp::CALL:

            if (result.empty()) {

                ss << "调用 " << arg1 << ", " << arg2;

            } else {

                ss << result << " = 调用 " << arg1 << ", " << arg2;

            }

            return ss.str();



        case IROp::PARAM:

            ss << "传参 " << arg1;

            return ss.str();



        case IROp::RET:

            ss << "返回 " << arg1;

            return ss.str();



        case IROp::RET_VOID:

            ss << "返回";

            return ss.str();



        case IROp::LOAD:

            ss << result << " = " << arg1 << "[" << arg2 << "]";

            return ss.str();



        case IROp::STORE:

            ss << arg1 << "[" << arg2 << "] = " << result;

            return ss.str();



        case IROp::ADDR:

            ss << result << " = &" << arg1;

            return ss.str();



        case IROp::DEREF:

            ss << result << " = *" << arg1;

            return ss.str();



        case IROp::DEREF_STORE:

            ss << "*" << arg1 << " = " << arg2;

            return ss.str();



        case IROp::DECL:

            ss << "声明 " << result << " = " << arg1;

            return ss.str();



        case IROp::DECL_NOINIT:

            ss << "声明 " << result;

            return ss.str();



        case IROp::NOP:

            return "空操作";



        case IROp::COMMENT:

            ss << "; " << arg1;

            return ss.str();



        default:

            return "???";

        }

    }

};



// IR Instruction列表

class IRProgram {

public:

    std::vector<Quadruple> instructions;

    int tempCounter;    // 临时Var计数器

    int labelCounter;   // 标签计数器



    IRProgram() : tempCounter(0), labelCounter(0) {}



    // 生成新的临时Var名

    std::string newTemp() {

        return "t" + std::to_string(++tempCounter);

    }



    // 生成新的标签名

    std::string newLabel(const std::string& prefix = "L") {

        return prefix + std::to_string(++labelCounter);

    }



    // 添加一条Instruction

    void emit(IROp op, const std::string& a1 = "",

        const std::string& a2 = "", const std::string& r = "") {

        instructions.push_back(Quadruple(op, a1, a2, r));

    }



    // 添加Comment

    void comment(const std::string& msg) {

        emit(IROp::COMMENT, msg);

    }



    // 添加标签

    void emitLabel(const std::string& label) {

        emit(IROp::LABEL, label);

    }



    // 计算字符串显示宽度（中文=2列，英文=1列）
    static int displayWidth(const std::string& s) {
        int w = 0;
        for (size_t i = 0; i < s.size(); ) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (c < 0x80)       { w += 1; i += 1; }   // ASCII
            else if ((c & 0xE0) == 0xC0) { w += 1; i += 2; }  // UTF-8 2-byte
            else if ((c & 0xF0) == 0xE0) { w += 2; i += 3; }  // UTF-8 3-byte (中文)
            else if ((c & 0xF8) == 0xF0) { w += 2; i += 4; }  // UTF-8 4-byte
            else                { w += 2; i += 2; }            // GBK fallback
        }
        return w;
    }

    // 按显示宽度右填充空格
    static std::string padRight(const std::string& s, int totalWidth) {
        int dw = displayWidth(s);
        int pad = totalWidth - dw;
        if (pad < 0) pad = 0;
        return s + std::string(pad, ' ');
    }

    // 打印所有Instruction
    void print(std::ostream& out = std::cout) const {
        out << "\n" << std::string(110, '=') << std::endl;
        out << "  中间代码 (四元式 - 三地址码)" << std::endl;
        out << std::string(110, '=') << std::endl;

        out << padRight("序号", 5)
            << padRight("操作码", 12)
            << padRight("参数1", 28)
            << padRight("参数2", 28)
            << padRight("结果", 14)
            << "指令" << std::endl;
        out << std::string(110, '-') << std::endl;

        for (size_t i = 0; i < instructions.size(); i++) {
            const auto& q = instructions[i];
            std::string opStr = q.opToString();
            std::string arg1Str = q.arg1.empty() ? "-" : q.arg1;
            std::string arg2Str = q.arg2.empty() ? "-" : q.arg2;
            std::string resStr = q.result.empty() ? "-" : q.result;

            out << padRight(std::to_string(i + 1), 5)
                << padRight(opStr, 12)
                << padRight(arg1Str, 28)
                << padRight(arg2Str, 28)
                << padRight(resStr, 14);
            out << q.toString() << std::endl;
        }
        out << std::string(110, '=') << std::endl;
    }

};



#endif

