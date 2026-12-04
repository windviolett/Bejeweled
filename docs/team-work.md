# 五人分工与接口

用 A–E 暂代组员姓名。各自从最新 `main` 建立分支，开发自己负责的 C++ 模块，用表中的入口验收，再向 `main` 提交 PR。

| 成员与分支 | 负责文件 | 独立开发入口 | 交付标准 |
|---|---|---|---|
| A `feat/board-model` | `board_model.hpp`、`src/board_model.cpp`、`tests/test_board_model.cpp` | 用固定 `BoardSnapshot` 和注入的补珠函数跑 `test_board_model` | 完成随机候选初盘，无初始三连。校验坐标，按列保序下落，按传入序列补珠。 |
| B `feat/match-engine` | `match_engine.hpp`、`src/match_engine.cpp`，新增 `tests/test_match_engine.cpp` | 用现有 `BoardModel`、固定棋盘和补珠序列单测 `MatchEngine` | 检测横竖连续三颗及以上，拒绝非法或无匹配的交换，匹配格去重后用 `std::queue` 处理，完成多轮级联和可走步检测。 |
| C `feat/game-controller` | `game_controller.hpp`、`src/game_controller.cpp`、`tests/test_game_controller.cpp` 和启动接线 | 给 `GameController` 传入固定棋盘工厂和替身 `MatchRules`，跑 `test_game_controller` | 确保随机开局有一步可走。每手扣一步，累加级联分数，步尽或无解结算，重开清空历史。把正式实现接入启动入口。 |
| D `feat/game-view` | `game_view.hpp`、`src/game_view.cpp`、`tests/test_game_view.cpp` | 用 `bejeweled.exe` 的固定棋盘或自定义 `GameActions` 开发界面 | 完成点选、交换反馈、结算和重开。按每轮结果展示消除、下落和补充，动画期间暂停棋盘输入。 |
| E `feat/history-and-tests` | `move_history.hpp`、`src/move_history.cpp`、`tests/test_move_history.cpp` 和集成用例 | 构造 `GameState` 检查 `std::stack`，用固定演示跑集成用例 | 撤销恢复棋盘、分数、步数及结束状态。整理四项课件回归用例、测试记录和可复现演示。 |

模块头文件在 `include/bejeweled`。共享接口变更由 C 协调，各成员的模块可先按现有接口独立开发。

## 共享接口

- `contracts.hpp` 由各模块共用。`Cell` 的顺序为 `(行, 列)`，代码从 0 开始编号，演示说明从 1 开始。`BoardSnapshot` 用二维 `std::array` 保存补满的棋盘。
- `BoardOperations` 提供 `swap` 和 `drop_and_refill`。输入是只读引用，结果按值返回，旧快照可用于回退、撤销和动画。补珠从左列到右列，同列从上到下。
- `MatchRules::resolve_swap` 返回按时间排序的 `CascadeRounds` 向量，每轮包含去重后的消除坐标和补满后的棋盘。空向量表示本次交换无效。`has_legal_move` 可以假设棋盘已稳定，检查走法时保持棋盘和补珠序列不变。
- `GameController` 接收棋盘工厂和匹配器，持有撤销栈。正式开局时，由启动接线组合 A 的候选盘生成和 B 的走法校验，向控制器提供稳定、有解的棋盘。
- `GameView` 通过 `GameActions` 提交按键操作。`state()` 返回当前状态的只读引用。播放动画前复制旧棋盘，再按 `try_swap` 返回的各轮快照更新。
- `MoveHistory` 用 `std::stack<GameState>` 保存有效手之前的状态。每次撤销回退一手，允许逐手撤销，恢复棋盘、分数、步数和结束状态。

当前参数沿用 6×6 和 5 种宝石，单局 20 个有效步，每颗宝石 10 分。示例匹配器只接受课件第 5 页的那次交换，固定补珠为 G、Y、P，完成一轮后结束演示。正式 `MatchEngine` 的两个方法已留好入口。

## 验收与合并

配置构建目录后，各成员可单独构建自己的测试目标。以下以 A 为例。

```powershell
cmake --build build --config Debug --target test_board_model
ctest --test-dir build -C Debug -R "^test_board_model$" --output-on-failure
```

B 可用 `kDemoBoard`、`kDemoFirst`、`kDemoSecond` 和 `kDemoCleared` 复现第 5 页的交换，并把通用匹配测试登记到 CTest。D 可运行固定演示或使用 `test_game_view` 验证 Win32 控件的交互。

合并前用固定棋盘覆盖无效交换回退、横竖交叉去重、连续级联、边界交换。各 PR 附自己的启动或测试命令。C 负责接线和合并后的整局验证，E 汇总可复现的案例。
