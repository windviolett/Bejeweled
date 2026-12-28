# GameView 初版测试记录

> 以下保留 D 分支当时的测试环境与结果。本轮已接入正式撤销栈，使用 MSVC 复测。最新结果以[验收表](test-cases.md)和[自动化日志](acceptance-log.txt)为准。

> 记录人：D　模块：`GameView`　分支：`feat/game-view`
> 对应 `team-work.md`：「每人保留本模块的提交、PR 和验收记录。记录初盘、操作、预期与实际结果。」

## 1. 环境

| 项 | 值 |
|---|---|
| 系统 | Windows 11 x64 |
| 编译器 | MinGW-w64 g++ 16.2.0（`-std=c++17 -Wall -Wextra -Wpedantic`） |
| 构建 | CMake 4.4.2 + Ninja |
| 图形 | Win32 + GDI+（无第三方依赖） |
| 测试日期 | 2026-12-18 |

## 2. 构建与复现

```bash
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON
cmake --build build
cmake --build build --target bejeweled     # 正式入口（EXCLUDE_FROM_ALL）
```

构建零警告；默认目标包含 `gameview_demo` 与各测试目标。三种离线驱动方式：

| 命令 | 作用 | 需要显示器 |
|---|---|---|
| `gameview_demo --selftest` | 纯函数 + 替身 + 视图交互自检（32 项） | 否 |
| `gameview_demo --playtest` | 整局回放，逐手校验显示层与模型一致 | 否 |
| `gameview_demo --shot shots` | 离屏渲染 10 张状态截图 | 否 |

正式 `bejeweled` 目标由 `src/main.cpp` + `GameView::create()/run()` 组成。E 的
`MoveHistory` 在 main 上尚未实现，所以当前正式窗口会在 `game_controller.cpp` 的
`new_game()` 调用 `MoveHistory::clear()` 时抛出 `std::logic_error`（由 `main` 捕获并弹框）。
这是 E 模块的待办，不是 `GameView` 的问题；D 的验收用替身和本地 `HistoryStub` 独立完成。

## 3. CTest 结果

```text
1/4 Test #1: game_controller ..................   Passed
2/4 Test #2: game_view_selftest ...............   Passed
3/4 Test #3: game_view_playtest ...............   Passed
4/4 Test #4: game_view_integration ............   Passed

100% tests passed out of 4
```

## 4. 用例一：`--selftest`（32 项全部通过）

完整输出见 [`gameview-selftest.txt`](gameview-selftest.txt)。分组如下：

| 分组 | 项数 | 覆盖内容 |
|---|---:|---|
| `cell_at` | 5 | 左上/右下边界、棋盘外、格内任意点；像素 → 格子 |
| `plan_fall` | 4 | 单列一空洞 6 条轨迹、幸存者下移、新珠从 -1 行落入、无空洞无轨迹 |
| 替身引擎 | 10 | 初盘有合法走法、填满、未结束；有效交换扣 1 步并计分；得分 = 消除颗数 × 10；每轮棋盘补满；无效交换不动模型 |
| 撤销 | 2 | 有效手后可撤销；恢复棋盘 / 分数 / 步数 |
| 视图交互 | 11 | 有效交换进入动画；动画期间点击、`R`、`Ctrl+Z` 不改变模型；动画结束显示层 == 模型且无空洞；步数耗尽后显示结算；重开后遮罩消失、显示层与模型一致、分数步数复位 |

**预期**：全部通过。**实际**：32 项全通过，退出码 0。

## 5. 用例二：`--playtest`（整局回放）

```text
== 整局回放 ==
  进行了 20 手，显示层与模型始终一致
  已结算，最终分数 890，剩余步数 0
  通过
```

**预期**：每手动画播完后 `displayed_board() == make_view_board(state().board)`；步数用完时
`finished == true` 并显示结算；重开后视图完全复位。
**实际**：20 手全部一致，890 分结算，重开后显示层与模型一致、遮罩消失、分数步数复位。

## 6. 用例三：真实控制器联调（10 项全部通过）

`tests/game_view_integration_tests.cpp` 使用真实 `GameController + MatchEngine + BoardModel`
与 `project-design.md` 的固定棋盘，`MoveHistory` 暂用本地 `HistoryStub` 代替：

- 初始显示层 == 模型；
- 交换 `(2,2)` 与 `(3,2)` 后启动动画；动画期间 `R` / `Ctrl+Z` 不改变控制器状态；
- 动画播完后显示层 == 模型，得 30 分、剩 19 步、未结束；
- `Ctrl+Z` 恢复分数 0、步数 20，显示层 == 模型；无历史时撤销不改变状态。

完整输出见 [`gameview-integration-test.txt`](gameview-integration-test.txt)。

## 7. 用例四：固定初盘的连续级联（可复现演示）

固定初盘（R/G/Y/P/B）：

```text
列      0  1  2  3  4  5
行 0    G  G  Y  B  P  R
行 1    G  G  R  R  Y  B
行 2    R  R  P  Y  B  P
行 3    B  P  Y  G  R  Y
行 4    Y  G  B  P  G  B
行 5    P  Y  G  B  P  R
```

**操作**：交换 `(行1,列2)` 与 `(行2,列2)`；**固定补珠序列**：`G, G, Y`。

**预期**：第 2 行形成 `R R R`，第 1 轮消除 3 颗；补珠后触发第 2 轮，界面出现“连击 ×2”；
各轮累加得分，一手只扣 1 步；结束后显示层 == 模型。
**实际**：当前离屏截图记录级联三轮共消除 12 颗、得 120 分、剩 19 步；第 2 轮显示“连击 ×2”
（`shots/09-combo.png`），落定后显示层与模型一致（`shots/10-cascade-settled.png`）。

## 8. 界面截图

`gameview_demo --shot shots` 产出的 10 张，均可离线复现：

| 文件 | 状态 |
|---|---|
| `shots/01-idle.png` | 开局棋盘、分数 0、步数 20、底部撤销/新局按钮 |
| `shots/02-selected.png` | 选中高亮 |
| `shots/03-swap.png` | 交换动画中 |
| `shots/04-clear.png` | 第 1 轮消除 |
| `shots/05-fall.png` | 下落补珠中 |
| `shots/06-settled.png` | 一手结束、棋盘稳定 |
| `shots/07-over.png` | 结算界面 |
| `shots/08-crafted-board.png` | 第 7 节固定初盘 |
| `shots/09-combo.png` | 第 2 轮，显示“连击 ×2”，输入锁定 |
| `shots/10-cascade-settled.png` | 级联落定 |

## 9. 课件最低测试集对照（D 侧证据）

| 测试用例 | D 侧证据 | 状态 |
|---|---|---|
| TC-01 无效交换回退 | `--selftest` 替身“无效交换不动棋盘、分数和步数”；窗口路径由 `Bounce` 回弹并提示重新选择 | D 视图路径已覆盖；规则正确性由 C/B 负责 |
| TC-02 交叉匹配去重 | 视图按 `CascadeRound::cleared` 原样播放、不做二次去重；是否重复播放取决于 B 的 `find_matches` 去重 | 依赖 B，联调时用 B 的十字用例确认 |
| TC-03 连续级联 | 固定初盘多轮消除、连击 ×2、`--playtest` 20 手 | 已覆盖 |
| TC-04 边界格 | `--selftest` 中 `cell_at` 的边界断言；点击棋盘外/非相邻格不会越界或提交 | D 坐标层已覆盖；越界交换的规则判断属 A/B |
| TC-05 撤销恢复 | `--selftest` 替身撤销；联调测试在真实控制器上 Ctrl+Z 恢复 0 分/20 步并同步显示层 | 已覆盖（视图路径） |
| TC-06 连续撤销（LIFO） | `GameController` CTest 覆盖；视图每次 Ctrl+Z 只调一次 `undo()` 并 `reset_view()` | 控制器已覆盖；视图验证单次路径 |
| TC-07 无历史撤销 | 联调测试“没有历史时撤销不改变状态”；`on_button` 显示“没有可撤销的操作。” | 已覆盖 |
| TC-08 重开清历史 | `--selftest` 视图重开后遮罩消失、显示层一致、分数步数复位；`game_controller` CTest 覆盖重开清历史 | D 视图 + C 控制器已覆盖 |

## 10. 已知限制

- 无自动化真实鼠标事件测试；交互通过直接调用 `handle_click/handle_key`、离屏截图和真实控制器联调覆盖。
- 视图固定客户区 520×700（`SetProcessDPIAware`），不做窗口缩放；高 DPI 下不拉伸布局。
- 中文字体优先 Microsoft YaHei UI，系统没有时回退到 GDI+ 通用无衬线字体。
- 正式 `bejeweled` 入口目前受 E 的 `MoveHistory` 待办影响；E 合入后无需修改 `game_view.cpp`。
- 仅在 MinGW-w64 g++ 16.2 + CMake/Ninja 下实测；MSVC 构建标志已配置但未在本机执行。
