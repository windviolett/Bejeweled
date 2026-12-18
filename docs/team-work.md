# 项目管理文档

## 当前进度

已确定玩法、五人分工和 C++ 接口。A 的 `BoardModel`、B 的 `MatchEngine`、C 的回合控制/摘要/启动入口、D 的 `GameView` 已合入 main；D 已用 `GameActions` 替身和真实控制器联调测试完成独立验收。E 的 `MoveHistory` 仍待实现，正式窗口联调需等待 E 合入。

## 五人分工

用 A–E 暂代组员姓名。每人负责表中模块的头文件和源文件。棋盘规则与可复用的固定输入见[项目设计文档](project-design.md)。

| 成员 | 功能分支 | 负责模块与源码 |
|---|---|---|
| A | `feat/board-model` | `BoardModel` [源码](../src/board_model.cpp) |
| B | `feat/match-engine` | `MatchEngine` [源码](../src/match_engine.cpp) |
| C | `feat/game-controller` | `GameController`、启动接线 [源码](../src/game_controller.cpp) |
| D | `feat/game-view` | `GameView` [源码](../src/game_view.cpp) |
| E | `feat/history-and-tests` | `MoveHistory`、回归用例 [源码](../src/move_history.cpp) |

### A 棋盘和补珠

- `make_initial_board` 逐格生成填满且无初始三连的候选盘，把是否有合法走法的判断交给 B 和 C。
- `swap` 检查两个坐标并返回交换后的棋盘副本。`drop_and_refill` 将标记的格子清除，按列保序下落，调用注入的补珠函数填满空格。
- 独立验收用固定棋盘和补珠序列检查边界、交换前后快照、下落顺序及补珠数量。

### B 匹配、消除和级联

- `find_matches` 扫描所有横向和纵向的连续同类宝石，收集长度至少为 3 的段，交叉格只收录一次。
- `resolve_swap` 判断坐标边界、相邻和交换后的匹配。有效时将去重坐标入队，调用 A 的下落补珠，每轮保存一份结果，循环到棋盘稳定。
- `has_legal_move` 枚举相邻交换并检查匹配，供 C 判断开局和结算。
- 独立验收用固定棋盘及 `BoardOperations` 的替身，覆盖失败交换、交叉去重、两轮级联和无合法走法。

### C 回合控制和联调

- `new_game` 筛出可走初盘，设置 0 分和 20 步，清空历史。连续 100 个候选盘都无解时抛出 `std::runtime_error`，原局和撤销记录保持不变。D 在重开按钮的处理函数中捕获该异常并提示玩家重试。
- `try_swap` 只对有效手保存旧状态、累计各轮得分和扣一步。步尽或最终棋盘无合法走法时标记结算。`undo` 根据 E 返回的快照恢复分数、步数、棋盘和结束状态。
- 回合摘要由 C 实现。`summarize_turn` 将各轮消除记录汇总为轮数、颗数和本手得分，供 `try_swap` 计分和 D 的界面反馈使用。可用设计文档中的空记录与两轮消除用例验收。
- [Windows 入口](../src/main.cpp)在创建界面前初始化新局。联调时显式构建 `bejeweled` 目标。
- [独立测试](../tests/game_controller_tests.cpp)使用固定棋盘工厂、`MatchRules` 和 `UndoHistory` 的替身，覆盖无效手、级联计分、结算、连续撤销和重开。启用 `BUILD_TESTING` 后构建 `game_controller_tests`，对应的 CTest 用例名为 `game_controller`。

### D 窗口、操作和动画

- `create`、`run`、`window_proc` 负责 Win32 控件、窗口消息循环和资源释放。棋盘显示包括 36 个格子、选中状态、分数、步数、撤销和新局按钮。
- `on_button` 和 `on_cell` 处理点选、取消、交换、撤销和重开，通过 `GameActions` 提交操作。无效交换提示玩家重新选择。
- `start_cascade_animation` 和 `advance_animation` 按级联记录展示每轮，播放期间拦住会改变游戏状态的操作。
- 独立验收用返回固定状态和逐轮快照的 `GameActions` 替身，检查点选反馈、连续级联、输入锁定和结算显示。

### E 撤销栈和回归验证

- `push` 保存一份 `GameState` 副本。`pop` 取出最近一条记录，栈空时返回 `std::nullopt`。`clear` 清空上一局记录。
- 独立验收用两份可区分的状态检查后进先出、空栈和清空。C 负责在回合中调用这些接口。
- 整理课件要求的无效交换、交叉匹配、连续级联和边界格用例，记录固定输入、预期结果和联调后的实际结果。

## 分支与合并

每人从最新 `main` 创建自己的功能分支，用自己的 GitHub 账号提交。共享接口发生变更时，由 C 协调受影响的成员。各自在 PR 中登记负责的模块、完成内容和可复现的验收结果，联调后合入 `main`。

## 实训里程碑

| 课件节点 | 计划产出 |
|---|---|
| 第 12 周 需求与设计 | 游戏规则、代码骨架、分工表和验收标准。 |
| 第 14 周 中期版本 | 核心玩法实现，完成模块联调与中期演示。 |
| 第 16 周 最终答辩 | 完成回归测试，整理提交包并核对个人贡献。 |

## 提交记录与材料

- 每人保留本模块的提交、PR 和验收记录。记录初盘、操作、预期与实际结果，便于答辩时复现。
- 最终提交包包含可运行程序、源代码、必要数据、项目设计文档、项目管理文档、测试记录、答辩材料及个人贡献说明。
