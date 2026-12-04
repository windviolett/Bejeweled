# 五人分工与接口

用 A–E 暂代组员姓名。每人从同一个骨架版本建立自己的分支，先用表中的入口验收，再提交各自模块的 PR。实际姓名可以填到对应任务里。

| 成员与分支 | 负责文件 | 独立开发入口 | 交付标准 |
|---|---|---|---|
| A `feat/board-model` | `bejeweled/board_model.py` 和 `tests/test_board_model.py` | 用固定棋盘和自定义补珠函数单测 | 完成随机候选初盘，无初始三连。校验坐标，按列保序下落，按传入序列补珠。固定输入可复现。 |
| B `feat/match-engine` | `bejeweled/match_engine.py` 和 `tests/test_match_engine.py` | 直接用骨架的 `BoardModel` 和固定补珠序列，实现 `MatchEngine` 的两个接口 | 检测横竖连续三颗及以上，拒绝非法或无匹配的交换，匹配格去重入队，完成多轮级联和可走步检测。 |
| C `feat/game-controller` | `bejeweled/game_controller.py`、`tests/test_game_controller.py` 和启动接线 | 注入会返回固定回合结果的匹配器，测试状态变化 | 确保随机开局至少有一步可走。每手只扣一步，正确累加级联分数，步尽或无解结算，重开清空历史。联调时把正式实现接入入口。 |
| D `feat/game-view` | `bejeweled/game_view.py` | 用 `python -m bejeweled` 和固定棋盘演示开发界面 | 完成点选、交换反馈、结算和重开。按每轮结果展示消除、下落和补充，动画期间暂停棋盘输入。 |
| E `feat/history-and-tests` | `bejeweled/move_history.py`、`tests/test_move_history.py` 和集成用例 | 构造几个 `GameState` 测栈，用固定演示跑集成用例 | 撤销恢复棋盘、分数、步数及结束状态。整理四项课件回归用例、测试记录和可复现演示。 |

## 共享接口

- `contracts.py` 由各模块共用。`Cell` 的顺序为 `(行, 列)`，代码从 0 开始编号，演示说明从 1 开始。`BoardSnapshot` 是不可变的二维元组，包含补满的棋盘。
- `BoardOperations` 提供 `swap` 和 `drop_and_refill`。每次返回新棋盘，旧快照可以直接用于回退、撤销和动画。补珠从左列到右列，同列从上到下。
- `MatchRules.resolve_swap` 返回按时间排序的 `CascadeRound`，每轮包含去重后的消除坐标和补满后的棋盘。空元组表示本次交换无效。`has_legal_move` 可以假设棋盘已稳定，检查走法时保持棋盘和补珠序列不变。
- `GameController` 接收棋盘工厂、匹配器和撤销栈。正式开局时，由启动接线组合 A 的候选盘生成和 B 的走法校验，向控制器提供稳定、有解的棋盘。
- `GameView` 只通过 `GameActions` 读取状态和提交按键操作。算法同步返回每轮结果，界面可用交换前的棋盘和这些结果做动画。
- `MoveHistory` 按后进先出保存有效手之前的状态。每次撤销回退一手，允许逐手撤销。状态覆盖棋盘、分数、步数和是否结束。

当前参数沿用 6×6 和 5 种宝石，单局 20 个有效步，每颗宝石 10 分。示例匹配器只接受课件第 5 页的那次交换，固定补珠为 G、Y、P，完成一轮后结束演示。正式 `MatchEngine` 的两个方法已留好入口。

## 验收与合并

```bash
python -m unittest discover -s tests -p "test_board_model.py" -v
python -m unittest discover -s tests -p "test_game_controller.py" -v
python -m unittest discover -s tests -p "test_move_history.py" -v
python -m bejeweled --smoke
```

B 可以从 `DEMO_BOARD`、`DEMO_SWAP` 和 `DEMO_CLEARED` 开始，先验证第 5 页的交换，再补通用匹配测试。D 可用同一个演示跑真实窗口，也可传入符合 `GameActions` 的替身验证界面。

合并前用固定棋盘覆盖无效交换回退、横竖交叉去重、连续级联、边界交换。各 PR 附自己的启动或测试命令。C 负责接线和合并后的整局验证，E 汇总可复现的案例。
