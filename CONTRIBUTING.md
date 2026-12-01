# 贡献指南

## 开发环境

项目使用 Clang 和 CMake，C 源文件采用 C11，C++ 源文件采用 C++20。开发环境需要 Clang（`clang` 和 `clang++`）、CMake 3.16 或更新版本、Ninja、`pkg-config`，以及 gtkmm 4（`gtkmm-4.0`）和 yaml-cpp 的开发包。CMake 已为 Clang 启用 `-Wall -Wextra -Wpedantic`，提交前应处理本次修改引入的警告。

在仓库根目录执行以下命令：

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/campus-nav
```

使用 VS Code 时，可以运行 `build and run` 任务，或安装 CodeLLDB 后使用 `Debug campus-nav` 配置调试。

## 代码规范

使用仓库中的 `.clang-format` 格式化修改过的代码。缩进统一为两个空格，Tab 显示宽度为两格，缩进使用空格。左花括号与语句写在同一行，二元运算符两侧留空格，逗号后留空格。指针声明中的 `*` 跟随变量名，例如 `char *str`。每条声明尽量只声明一个变量。

普通变量使用 `snake_case`，类和结构体使用 `PascalCase`，宏和命名常量使用 `UPPER_SNAKE_CASE`，函数使用 `camelCase`。C++ 跨文件接口通过模块命名空间组织，例如 `data::buildMap()`，仅在当前源文件使用的辅助函数放入匿名命名空间。若新增 C 模块，跨文件函数使用统一的模块前缀，文件内辅助函数声明为 `static`。

C++ 代码优先使用标准库容器和 RAII 管理资源。C 代码应检查文件打开、内存分配等操作的返回值，并在各个退出路径上释放资源。读取地图等外部数据时，错误信息应尽量指出出错的字段或对象。用有意义的常量替代含义不明的数字，注释主要解释设计原因和容易误解的边界条件。

## Git 规范

源码和文档使用 UTF-8 编码、LF 换行。提交信息遵循 Conventional Commits，可用 `feat:`、`fix:`、`refactor:`、`docs:`、`style:`、`test:`、`build:`、`chore:` 等前缀。提交信息由提交者本人手写。每个提交聚焦一项改动。已推送的历史通过新增提交或 `git revert` 修正，禁止强制推送或以其他方式重写远程历史。

在独立分支上开发，分支可命名为 `feature/xxx`、`fix/xxx` 或 `refactor/xxx`。改动通过 Pull Request 合入 `main`。每个 PR 聚焦一项工作，说明修改内容、影响范围和验证方法，至少由一名其他成员审阅。审阅重点包括功能逻辑、边界条件、错误处理、资源管理和可维护性。必须解决的问题处理完毕后再按团队统一的方式合并。有对应 Issue 时，在 PR 中关联。

## 文件组织

`main.cpp` 是应用入口，`src/` 存放项目模块及其头文件，`maps/` 存放地图数据，地图格式见 [地图说明](maps/README.md)。新增 C++ 模块时，将 `.cpp` 和对应的 `.hpp` 放在一起，头文件沿用 `#pragma once`。新增实现文件时，将其加入根目录的 `CMakeLists.txt` 中的 `campus-nav` 目标。提交时排除构建产物、临时文件、IDE 缓存和本地环境文件。

## AI 使用

AI 可用于解释报错、查询资料、讨论实现思路或辅助检查代码。贡献者应理解并能解释自己提交的代码和设计，不可直接提交由 AI 撰写的代码。提交信息须由本人编写，代码审阅由所有成员负责。
