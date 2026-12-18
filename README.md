# 宝石消消乐

数据结构综合实训项目，使用 C++17 和 CMake。C 已实现回合控制、回合摘要和 Windows 启动入口。其余模块仍有待实现的函数，完整游戏尚不能游玩。

| 目录或文件 | 内容 |
|---|---|
| `include/bejeweled/` | C++ 模块声明、棋盘快照、坐标和回合结果 |
| `src/` | 五个模块和 Windows 入口，待实现的函数用 TODO 标明负责人 |
| `tests/game_controller_tests.cpp` | 用固定棋盘和模拟接口独立检查回合控制 |
| `CMakeLists.txt` | 核心库、Windows 界面库、应用和测试的构建目标 |

- [项目设计文档](docs/project-design.md)记录玩法、模块间的数据传递和固定棋盘验收用例。
- [项目管理文档](docs/team-work.md)列出每人的文件、具体函数、独立验收和里程碑。
