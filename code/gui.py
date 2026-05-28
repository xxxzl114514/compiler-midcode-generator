# -*- coding: utf-8 -*-
"""
Rust词法分析器、语法分析器、语义分析器和中间代码生成器 - GUI前端
使用Python tkinter构建
"""

import tkinter as tk
from tkinter import ttk, scrolledtext, messagebox, filedialog
import subprocess
import os
import tempfile
import sys

# 字体设置
CODE_FONT = ("Consolas", 14)
LABEL_FONT = ("Microsoft YaHei", 12, "bold")
BUTTON_FONT = ("Microsoft YaHei", 11)

SAMPLE_CODE = """fn fibonacci(n: i32) -> i32 {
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
}"""

class CodeInputWindow:
    """代码输入窗口"""
    def __init__(self, root, on_run_callback):
        self.root = root
        self.on_run_callback = on_run_callback
        self.root.title("代码输入 - Rust编译器前端")
        self.root.geometry("800x600")

        # 主框架
        main_frame = ttk.Frame(root, padding="10")
        main_frame.pack(fill=tk.BOTH, expand=True)

        # 标题
        title_label = ttk.Label(main_frame, text="代码输入", font=LABEL_FONT)
        title_label.pack(pady=10)

        # 按钮框架
        button_frame = ttk.Frame(main_frame)
        button_frame.pack(pady=10)

        tk.Button(button_frame, text="打开文件", command=self.open_file, width=12, font=BUTTON_FONT).pack(side=tk.LEFT, padx=5)
        tk.Button(button_frame, text="运行分析", command=self.run_analysis, width=12, font=BUTTON_FONT).pack(side=tk.LEFT, padx=5)
        tk.Button(button_frame, text="清空输出", command=self.clear_output, width=12, font=BUTTON_FONT).pack(side=tk.LEFT, padx=5)
        tk.Button(button_frame, text="示例代码", command=self.load_sample, width=12, font=BUTTON_FONT).pack(side=tk.LEFT, padx=5)

        # 代码输入区域
        self.code_text = scrolledtext.ScrolledText(main_frame, font=CODE_FONT, wrap=tk.NONE)
        self.code_text.pack(fill=tk.BOTH, expand=True, pady=10)

        # 状态栏
        self.status_var = tk.StringVar(value="就绪")
        status_bar = ttk.Label(main_frame, textvariable=self.status_var,
                               relief=tk.SUNKEN, anchor=tk.W, font=("Microsoft YaHei", 10))
        status_bar.pack(fill=tk.X, pady=(5, 0))

        # 加载示例代码
        self.load_sample()

    def open_file(self):
        """打开文件"""
        filename = filedialog.askopenfilename(
            title="选择源代码文件",
            filetypes=[("所有文件", "*.*"), ("Rust文件", "*.rs"), ("文本文件", "*.txt")]
        )
        if filename:
            try:
                with open(filename, 'r', encoding='GBK') as f:
                    content = f.read()
                self.code_text.delete('1.0', tk.END)
                self.code_text.insert('1.0', content)
                self.status_var.set(f"已打开: {filename}")
            except Exception as e:
                messagebox.showerror("错误", f"无法打开文件: {str(e)}")

    def load_sample(self):
        """加载示例代码"""
        self.code_text.delete('1.0', tk.END)
        self.code_text.insert('1.0', SAMPLE_CODE)
        self.status_var.set("已加载示例代码")

    def clear_output(self):
        """清空输出"""
        self.code_text.delete('1.0', tk.END)
        self.status_var.set("已清空")

    def run_analysis(self):
        """运行分析"""
        try:
            if not self.root.winfo_exists():
                return
        except:
            return

        code = self.code_text.get('1.0', tk.END).strip()
        if not code:
            messagebox.showwarning("警告", "请输入代码")
            return

        self.status_var.set("正在分析...")

        if self.on_run_callback:
            try:
                self.on_run_callback(code)
            except Exception as e:
                print(f"分析出错: {e}")
                return

        self.status_var.set("分析完成")

    def get_code(self):
        """获取代码"""
        return self.code_text.get('1.0', tk.END).strip()


class ResultWindow:
    """结果展示窗口"""
    def __init__(self, title):
        self.window = tk.Toplevel()
        self.window.title(title)
        self.window.geometry("1800x750")

        # 主框架
        main_frame = ttk.Frame(self.window, padding="10")
        main_frame.pack(fill=tk.BOTH, expand=True)

        # 标题
        title_label = ttk.Label(main_frame, text=title, font=LABEL_FONT)
        title_label.pack(pady=10)

        # 结果文本区域
        self.result_text = scrolledtext.ScrolledText(main_frame, font=CODE_FONT, wrap=tk.NONE)
        self.result_text.pack(fill=tk.BOTH, expand=True)

    def set_content(self, content):
        """设置内容"""
        self.result_text.delete('1.0', tk.END)
        self.result_text.insert('1.0', content)

    def clear(self):
        """清空内容"""
        self.result_text.delete('1.0', tk.END)


class RustCompilerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Rust编译器前端 - 词法分析·语法分析·语义分析·中间代码生成")
        self.root.geometry("450x250")

        # 设置样式
        style = ttk.Style()
        style.theme_use('clam')

        # 主框架
        main_frame = ttk.Frame(root, padding="20")
        main_frame.pack(fill=tk.BOTH, expand=True)

        # 标题
        title_label = ttk.Label(main_frame, text="Rust编译器前端",
                                font=("Microsoft YaHei", 18, "bold"))
        title_label.pack(pady=10)

        subtitle_label = ttk.Label(main_frame, text="词法分析 · 语法分析 · 语义分析 · 中间代码生成",
                                   font=("Microsoft YaHei", 11))
        subtitle_label.pack(pady=5)

        # 打开窗口按钮
        tk.Button(main_frame, text="打开代码输入窗口", command=self.open_code_window,
                   width=20, font=BUTTON_FONT).pack(pady=15)

        # 结果窗口（初始为空，运行时创建）
        self.lexer_window = None
        self.parser_window = None
        self.semantic_window = None
        self.ir_window = None

    def open_code_window(self):
        """打开代码输入窗口"""
        code_win = tk.Toplevel(self.root)
        self.code_window = CodeInputWindow(code_win, self.run_analysis)

    def run_analysis(self, code=None):
        """运行分析（作为回调函数）"""
        try:
            if not self.root.winfo_exists():
                return
        except:
            return

        if code is None:
            if hasattr(self, 'code_window') and self.code_window:
                try:
                    if not self.code_window.root.winfo_exists():
                        messagebox.showwarning("警告", "代码输入窗口已关闭，请重新打开")
                        self.code_window = None
                        return
                    code = self.code_window.get_code()
                except:
                    messagebox.showwarning("警告", "代码输入窗口已关闭，请重新打开")
                    self.code_window = None
                    return
            else:
                messagebox.showwarning("警告", "请先打开代码输入窗口")
                return

        if not code:
            messagebox.showwarning("警告", "请输入代码")
            return

        # 检查结果窗口，不存在则创建
        try:
            if self.lexer_window is None or not self.lexer_window.window.winfo_exists():
                self.lexer_window = ResultWindow("词法分析结果")
        except:
            self.lexer_window = ResultWindow("词法分析结果")

        try:
            if self.parser_window is None or not self.parser_window.window.winfo_exists():
                self.parser_window = ResultWindow("语法分析结果 (AST)")
        except:
            self.parser_window = ResultWindow("语法分析结果 (AST)")

        try:
            if self.semantic_window is None or not self.semantic_window.window.winfo_exists():
                self.semantic_window = ResultWindow("语义分析结果")
        except:
            self.semantic_window = ResultWindow("语义分析结果")

        try:
            if self.ir_window is None or not self.ir_window.window.winfo_exists():
                self.ir_window = ResultWindow("中间代码 (IR)")
        except:
            self.ir_window = ResultWindow("中间代码 (IR)")

        # 创建临时文件
        with tempfile.NamedTemporaryFile(mode='w', suffix='.rs',
                                         encoding='GBK', delete=False) as f:
            f.write(code)
            temp_file = f.name

        try:
            # 获取 exe 文件路径（按优先级搜索多个位置）
            search_paths = []

            if getattr(sys, 'frozen', False):
                # PyInstaller 打包后，exe 嵌入在临时目录中
                search_paths.append(sys._MEIPASS)
            else:
                # 源码运行时，从多个可能位置查找
                script_dir = os.path.dirname(os.path.abspath(__file__))
                parent_dir = os.path.dirname(script_dir)
                # 1. 同目录
                search_paths.append(script_dir)
                # 2. 上级目录
                search_paths.append(parent_dir)
                # 3. 上级目录的可运行exe子文件夹
                search_paths.append(os.path.join(parent_dir, "可运行exe-中间代码生成器"))
                # 4. 上级目录的可运行exe-词法语法分析器子文件夹（备用）
                search_paths.append(os.path.join(parent_dir, "可运行exe-词法语法分析器"))

            # 补充：当前工作目录和 exe 所在目录
            search_paths.append(os.getcwd())
            search_paths.append(os.path.dirname(sys.executable))

            exe_path = None
            exe_names = ["rust_compiler_ir.exe", "rust_compiler.exe"]
            for base_path in search_paths:
                for name in exe_names:
                    candidate = os.path.join(base_path, name)
                    if os.path.exists(candidate):
                        exe_path = candidate
                        break
                if exe_path:
                    break

            if not exe_path:
                messagebox.showerror("错误",
                    "找不到 rust_compiler_ir.exe 或 rust_compiler.exe\n"
                    "请确保可执行文件在正确的位置。")
                return

            # 运行分析器（输出纯 ASCII，无编码问题）
            result = subprocess.run(
                [exe_path, temp_file],
                capture_output=True,
                encoding='utf-8',
                errors='replace',
                creationflags=subprocess.CREATE_NO_WINDOW if sys.platform == 'win32' else 0
            )

            output = result.stdout + result.stderr

            # 解析输出 分为四个部分
            lexer_output, parser_output, semantic_output, ir_output = self.parse_output(output)

            # 显示结果
            try:
                if self.lexer_window.window.winfo_exists():
                    self.lexer_window.set_content(lexer_output)
            except:
                pass

            try:
                if self.parser_window.window.winfo_exists():
                    self.parser_window.set_content(parser_output)
            except:
                pass

            try:
                if self.semantic_window.window.winfo_exists():
                    self.semantic_window.set_content(semantic_output)
            except:
                pass

            try:
                if self.ir_window.window.winfo_exists():
                    self.ir_window.set_content(ir_output)
            except:
                pass

        except Exception as e:
            messagebox.showerror("错误", f"运行失败: {str(e)}")
        finally:
            try:
                os.unlink(temp_file)
            except:
                pass

    def parse_output(self, output):
        """Parse output into lexer, parser, semantic and IR sections using ASCII markers"""
        lines = output.split('\n')
        lexer_output = []
        parser_output = []
        semantic_output = []
        ir_output = []

        current_section = 'header'  # header, lexer, parser, semantic, ir

        for line in lines:
            # Detect section markers
            if '@@@IR@@@' in line:
                current_section = 'ir'
                continue
            elif '@@@SEMANTIC ANALYSIS@@@' in line:
                current_section = 'semantic'
                continue
            elif '@@@PARSER@@@' in line:
                current_section = 'parser'
                continue
            elif '@@@LEXER@@@' in line:
                current_section = 'lexer'
                continue
            elif '@@@DONE@@@' in line:
                continue
            # Skip status lines
            elif 'Test:' in line or 'Code:' in line:
                continue
            elif '===' in line and 'passed' in line:
                continue
            elif '===' in line and 'Rust Compiler' in line:
                continue
            elif 'Analyzing file' in line:
                continue
            elif 'File empty' in line or 'Can not open' in line:
                continue
            elif 'All tests' in line:
                continue

            # Route to correct section
            if current_section == 'ir':
                ir_output.append(line)
            elif current_section == 'semantic':
                semantic_output.append(line)
            elif current_section == 'parser':
                parser_output.append(line)
            elif current_section == 'lexer':
                lexer_output.append(line)
            else:
                # header section (program title etc.), add to lexer
                lexer_output.append(line)

        return ('\n'.join(lexer_output).strip(),
                '\n'.join(parser_output).strip(),
                '\n'.join(semantic_output).strip(),
                '\n'.join(ir_output).strip())


def main():
    """主函数"""
    root = tk.Tk()

    # 设置 DPI 感知（Windows高分辨率屏幕）
    try:
        from ctypes import windll
        windll.shcore.SetProcessDpiAwareness(1)
    except:
        pass

    app = RustCompilerGUI(root)
    root.mainloop()


if __name__ == "__main__":
    main()
