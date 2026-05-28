# 编译原理课程设计 —— Rust 语言子集编译器前端

编译原理课程项目，实现了一个 **Rust 语言子集**的编译器前端，支持从源代码到中间代码的完整翻译流程。

## 功能特性

- **词法分析** —— 将源码分解为 Token 流
- **语法分析** —— 递归下降解析，构建 AST（抽象语法树）
- **语义分析** —— 类型检查、作用域检查、可变性检查等 10+ 项检查
- **中间代码生成** —— 遍历 AST 生成四元式（三地址码）IR
- **图形界面** —— 基于 Python tkinter 的可视化编辑器，支持代码编辑、运行分析、结果展示

## 整体架构

```
源码 (Rust-like)
    |
    v
[词法分析器 Lexer]  --> Token 序列
    |
    v
[语法分析器 Parser] --> AST（抽象语法树）
    |
    v
[语义分析器 SemanticAnalyzer] --> 类型/作用域/可变性检查
    |
    v
[中间代码生成器 IRGenerator] --> 四元式（三地址码）IR
```

## 技术栈

| 模块 | 语言 |
|------|------|
| 编译器核心（词法/语法/语义/IR） | C++ |
| 图形界面 | Python (tkinter) |
| 打包发布 | PyInstaller |

## 项目结构

```
├── code/                          # 源代码
│   ├── main.cpp                   # 入口 & 测试用例
│   ├── lexer.h / lexer.cpp        # 词法分析器
│   ├── parser.h / parser.cpp      # 语法分析器
│   ├── semantic_analyzer.h/cpp    # 语义分析器
│   ├── ir.h                       # IR 数据结构定义
│   ├── ir_generator.h/cpp         # 中间代码生成器
│   ├── symbol_table.h/cpp         # 符号表
│   ├── error_reporter.h           # 错误报告
│   ├── gui.py                     # 图形界面
│   └── RustCompiler.spec          # PyInstaller 打包脚本
├── 文档/                          # 实验报告 & 设计文档
├── 可运行exe-中间代码生成器/       # 打包好的可执行程序
└── 可运行exe-词法语法分析器/       # 词法/语法分析独立版本
```

## 支持的语法 (Rust 子集)

- 函数定义、参数、返回值
- 变量声明（支持类型标注与类型推断）
- 可变变量 (`let mut`) / 不可变变量
- 算术表达式、比较表达式、逻辑表达式
- `if` / `else if` / `else` 条件分支
- `while` / `for` / `loop` 循环
- `break` / `continue`
- 数组操作
- 引用与解引用
- 递归函数（如 Fibonacci）

## 中间代码指令集

采用经典的四元式结构 `(op, arg1, arg2, result)`：

| 类别 | 指令 |
|------|------|
| 算术运算 | `ADD`, `SUB`, `MUL`, `DIV` |
| 比较运算 | `EQ`, `NE`, `GT`, `GE`, `LT`, `LE` |
| 控制流 | `LABEL`, `JMP`, `JZ`, `JNZ` |
| 函数调用 | `CALL`, `PARAM`, `RET`, `RET_VOID` |
| 内存操作 | `LOAD`, `STORE`, `ADDR`, `DEREF`, `DEREF_STORE` |
| 变量声明 | `DECL`, `DECL_NOINIT` |

## 运行方式

### 方式一：直接运行 exe

进入 `可运行exe-中间代码生成器/` 目录，双击 `RustCompiler.exe` 即可启动 GUI。

### 方式二：从源码编译运行

1. **编译 C++ 核心**：
   ```bash
   g++ -o rust_compiler_ir.exe code/main.cpp code/lexer.cpp code/parser.cpp code/semantic_analyzer.cpp code/ir_generator.cpp code/symbol_table.cpp
   ```

2. **运行 GUI**：
   ```bash
   cd code
   python gui.py
   ```

## 示例

输入代码：
```rust
fn fib(n: i32) -> i32 {
    if n <= 1 {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

fn main() {
    let result = fib(10);
}
```

生成的中间代码（四元式）片段：
```
1. LABEL fib
2. DECL n, i32
3. PARAM n
4. LE t1, n, 1
5. JZ t1, 8
6. RET n
7. JMP 13
8. LABEL 8
9. SUB t2, n, 1
...
```

## 课程信息

- 课程：编译原理
- 包含实验报告和设计说明文档（见 `文档/` 目录）
