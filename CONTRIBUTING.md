# 贡献指南

## 开发环境

项目使用 Clang 和 CMake，C 源文件采用 C11 标准，C++ 源文件采用 C++20 标准。开发环境需要 Clang（`clang` 和 `clang++`）、CMake 3.16 或更新版本、Ninja、`pkg-config`，以及 gtkmm 4（`gtkmm-4.0`）和 yaml-cpp 的开发包。CMake 已为 Clang 启用 `-Wall`、`-Wextra` 和 `-Wpedantic` 编译选项，提交前应处理本次修改引入的编译警告。

在仓库根目录执行以下命令，完成配置、构建和运行：

``` bash
cmake -S . -B build -G Ninja \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/campus-nav
```

使用 VS Code 时，可以通过 `build and run` 任务构建并运行项目，或安装 CodeLLDB 扩展后使用 `Debug campus-nav` 配置进行调试。

## 代码规范

使用仓库中的 `.clang-format` 配置格式化新增或修改的代码。统一使用两个空格缩进，Tab 显示宽度为两格，不使用制表符缩进。左花括号与对应的声明或语句位于同一行，二元运算符两侧留空格，逗号后留空格。指针声明中的 `*` 紧邻变量名，例如 `char *str`。每条声明尽量只声明一个变量。

普通变量使用 `snake_case`，类和结构体使用 `PascalCase`，宏和命名常量使用 `UPPER_SNAKE_CASE`，函数使用 `camelCase`。C++ 跨文件接口通过模块命名空间组织，仅供当前源文件使用的辅助函数放入匿名命名空间。C 模块的跨文件函数使用统一的模块前缀，仅供当前源文件使用的辅助函数声明为 `static`。

C++ 代码优先使用标准库容器和 RAII 管理资源。C 代码应检查文件打开、内存分配等操作的返回值，并确保各个退出路径均能正确释放资源。读取地图等外部数据时，应进行必要的有效性检查，错误信息应尽量指出出错的文件、字段或对象。使用具有明确含义的命名常量替代含义不明的数字。注释主要用于说明设计原因、实现约束和容易误解的边界条件，避免重复描述代码本身。

## Git 规范

源码和文档统一使用 UTF-8 编码及 LF 换行符。提交信息遵循 Conventional Commits 规范，可使用 `feat:`、`fix:`、`refactor:`、`docs:`、`style:`、`test:`、`build:`、`chore:` 等前缀。提交信息建议由提交者本人编写。每个提交应聚焦一项相对独立的改动，避免混入无关修改。已推送的提交历史应通过新增提交或 `git revert` 修正，禁止强制推送或以其他方式重写远程历史。

允许直接在 `main` 分支上开发、提交和合入改动，也可根据需要创建独立分支，例如 `feature/xxx`、`fix/xxx` 或 `refactor/xxx`。提交或合并前应进行必要的编译和功能验证。涉及核心架构、公共接口或较大范围的改动时，应提前与其他成员沟通，必要时通过 Pull Request 进行讨论和审阅。有对应 Issue 时，建议在提交信息或 Pull Request 中关联。

## 文件组织

新增 C++ 模块时，将 `.cpp` 实现文件与对应的 `.hpp` 头文件放在同一目录下，头文件统一使用 `#pragma once`。新增需要参与编译的源文件时，应将其加入根目录 `CMakeLists.txt` 中的 `campus-nav` 目标。不应提交构建产物、临时文件、IDE 缓存及个人环境配置，必要时通过 `.gitignore` 排除相关文件。

## AI 使用

允许使用 AI 解释报错、查询技术资料、讨论实现思路及辅助检查代码。贡献者应充分理解自己提交的代码及其设计，并能够解释相关实现。不得直接提交由 AI 生成的代码。团队成员共同进行代码审阅，贡献者应对自己提交的代码质量、功能正确性和可维护性负责。
