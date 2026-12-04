# 宝石消消乐

数据结构综合实训项目，使用 C++17 和 CMake。棋盘、消除规则、回合和撤销由 C++ 核心库提供，Windows 原生窗口通过统一接口读取和操作游戏状态。

## 构建与启动

准备支持 C++17 的编译器与 CMake 3.20 或更高版本。Windows 上可在安装了 C++ 桌面开发工具的 Visual Studio 开发者终端中，从仓库根目录运行以下命令。

```powershell
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
.\build\Debug\bejeweled.exe
```

以上运行路径使用 Visual Studio 生成器。用 Ninja 等单配置生成器时，可执行文件直接位于构建目录。`bejeweled_demo` 是控制台验证入口，核心库、控制台和核心测试可在支持 C++17 的编译环境单独构建。

窗口使用课件第 5 页的固定棋盘。依次点击第 3 行第 3 列和第 4 行第 3 列，三个蓝宝石会被消除，得分变为 30，剩余步数变为 19。这一手之后演示结算，可以撤销或重开。

## 小组开发

从最新的 `main` 建立各自的功能分支。成员职责、C++ 模块接口和独立测试命令见[分工与接口](docs/team-work.md)。随机开局、任意棋盘匹配、多轮级联和动画由对应成员接续实现。
