# 宝石消消乐

数据结构综合实训项目，使用 C++17 和 CMake。C 已实现回合控制、回合摘要和 Windows
启动入口；A 的 `BoardModel`、B 的 `MatchEngine`、D 的 `GameView` 已合入 main；
E 的 `MoveHistory` 仍待实现。因此正式 `bejeweled` 目标现在可以编译，但在 E 合入前
`new_game()` 会因 `MoveHistory::clear()` 抛出而无法启动新局；D 的离线自测使用
`GameActions` 替身，不依赖 E，可以独立运行。

| 目录或文件 | 内容 |
|---|---|
| `include/bejeweled/` | 共享契约 `contracts.hpp` 与各模块声明 |
| `src/` | 五个模块和 Windows 入口；未完成函数用 TODO 标明负责人 |
| `src/game_view.cpp`、`include/bejeweled/game_view.hpp` | D 岗 `GameView`：绘制、输入、动画状态机、结算、撤销/新局按钮 |
| `tools/gameview_demo.cpp` | D 岗离线自测/演示入口（`--selftest` / `--playtest` / `--shot`） |
| `tests/game_controller_tests.cpp` | C 岗回合控制独立测试 |
| `tests/game_view_integration_tests.cpp` | D 视图 + 真实 `GameController`/`MatchEngine`/`BoardModel` 的联调回归（E 的 `MoveHistory` 用 `HistoryStub` 代替） |
| `tests/fake_game_actions.*` | D 岗自测用的 `GameActions` 替身（不是正式规则实现） |
| `shots/` | D 岗 `--shot` 生成的 10 张界面截图 |
| `CMakeLists.txt` | 核心库、界面库、应用、演示驱动和测试目标 |

- [项目设计文档](docs/project-design.md)记录玩法、模块间的数据传递和固定棋盘验收用例。
- [项目管理文档](docs/team-work.md)列出每人的文件、具体函数、独立验收和里程碑。
- [GameView 设计说明](docs/gameview-design.md)和 [GameView 测试记录](docs/test-record.md)记录 D 岗的接口、动画、验收证据。

## 构建与验证

```bash
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure

# 正式入口（其他模块完成后显式构建）
cmake --build build --target bejeweled

# D 岗离线自测（不需要窗口/显示器）
build/gameview_demo --selftest
build/gameview_demo --playtest
build/gameview_demo --shot shots
```

当前 D 岗验收结果：`gameview_demo --selftest` 32 项全部通过，`--playtest` 回放 20 手、
最终 890 分且逐手显示层与模型一致，`game_view_integration_tests` 10 项全部通过；
CTest 4 个用例全部通过。E 合入 `MoveHistory` 后，正式 `bejeweled` 窗口可直接启动，
`game_view.cpp` 不需要改动。
