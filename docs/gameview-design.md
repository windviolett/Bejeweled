# GameView 模块设计说明

> 专题 06 · 宝石消消乐 · D 岗
> 关联文档：`docs/project-design.md`、`docs/team-work.md`
> 源码：`include/bejeweled/game_view.hpp`、`src/game_view.cpp`

## 1. 职责边界

`GameView` 是分层里的最外层，只做两件事：

1. **把模型状态画出来** —— 棋盘、选中格、分数、步数、结算界面；
2. **把鼠标/键盘操作翻译成控制器调用**。

它**不**判断能否消除、不**算**分、不**判**交换合法性。依据是 `project-design.md`「接口约定」
最后一条：界面通过 `GameActions` 读取状态和提交操作；`state()` 返回只读引用，动画前先复制
旧棋盘；播放期间暂停输入，完成后恢复输入或显示结算。

```
BoardModel(状态) → MatchEngine(算法) → GameController(回合/计分) → GameView(画面/交互)
                         依赖方向单一，箭头不可逆                     ↑ D 在这里
```

## 2. 对外接口

依赖（共享契约 `include/bejeweled/contracts.hpp`，A/B/C/E 共同使用）：

```cpp
class GameActions {
    const GameState& state() const noexcept;            // 只读；提交后会被就地改写
    CascadeRounds try_swap(Cell first, Cell second);    // 空 = 无效交换，模型不变
    bool undo();                                        // 恢复上一手之前
    void new_game();                                    // 新局 + 清空历史；无解候选盘耗尽时抛异常
};
```

`GameState` 包含 `board / score / moves_left / finished`；每一轮 `CascadeRound` 包含
`cleared`（本轮去重后的消除坐标）和 `board`（本轮下落补珠后的棋盘）。

提供（C 的 `src/main.cpp` 调用）：

```cpp
class GameView {
    GameView(GameActions& game, std::wstring hint);     // hint 显示在底部提示区
    bool create(HINSTANCE instance);                    // 创建窗口；不调用 new_game()
    int  run(int show_command);                         // 显示窗口 + 消息循环
    HWND window() const noexcept;
};
```

公开的可视/验收接口（`--selftest`、`--playtest`、`--shot` 与联调测试使用）：

```cpp
void paint(Gdiplus::Graphics&, int width, int height);
void handle_click(int px, int py);
void handle_key(unsigned vk, bool ctrl);
void tick(std::uint64_t now_ms);          // 时钟由调用方提供，窗口模式传 GetTickCount64()
bool animation_running() const;
const ViewBoard& displayed_board() const; // 动画播完后的回归判据
bool overlay_visible() const;
void sync_from_model();                   // 外部换状态后重新同步
void skip_animation();                    // 动画中跳到终态；空闲时切换加速
```

视图内部用 `ViewGem` / `ViewBoard`（六值：五种颜色 + `empty`）保存显示层；契约的
`Gem` 没有空值，`make_view_board()` 在边界处做转换。`empty` 只出现在消除/下落动画中间态。

## 3. 动画状态机

```
                提交有效交换
   Idle ─────────────────────────> Swap 130ms ──> Clear 170ms ──> Fall 240ms
     ↑                                                                 │
     │                                                 还有下一轮? ───┤ 是：回到 Clear（连击 ×N）
     │                                                                 └ 否：finish_turn()
     │
     └── 提交无效交换：Bounce 200ms（两颗宝石对顶一下再弹回，提示重新选择）
```

- 一轮 = `Clear`（消除）+ `Fall`（下落补珠），按 `CascadeRounds` 的顺序逐轮重复。
- 动画期间 `input_locked_ = true`：棋盘点击、`R` 新局、`Ctrl+Z` 撤销、底部撤销/新局按钮全部被拦住
  （`on_button` 统一检查状态）。`空格` 可直接跳到模型终态；空闲时空格切换加速模式。
- `finish_turn()` 在最后一轮结束后解锁输入、刷新分数步数，并读取 `state().finished` 决定是否显示结算遮罩。
- 结算后按 `Ctrl+Z` 调 `undo()`，控制器会重开上一手（`finished` 恢复为旧值），视图 `reset_view()` 后
  结算遮罩消失；结算遮罩上的“重新开始”和底部“新局”走同一个 `on_button`。

## 4. 关键决策

### 4.1 提交前按值复制旧棋盘

`try_swap` 会就地改写 `state()`，而动画需要**交换前**的画面：

```cpp
const BoardSnapshot before = game_.state().board;  // 复制
CascadeRounds rounds = game_.try_swap(a, b);
BoardSnapshot swapped = before;
std::swap(swapped[a.row][a.col], swapped[b.row][b.col]);
start_cascade_animation(std::move(swapped), std::move(rounds));
```

控制器失败时返回空级联且不修改模型；视图只播回弹并提示，不做业务回滚。

### 4.2 模型 / 视图双份棋盘

`display_` 是视图自己的副本，永远比模型“慢一步”：模型已经在终态，视图还在补间。验收判据：

```
一手动画播完后   displayed_board() == make_view_board(game_.state().board())
```

`--playtest` 对每一手、联调测试对固定棋盘都做这个比较。

### 4.3 下落轨迹是纯函数

```cpp
std::vector<GemMotion> plan_fall(const ViewBoard& withHoles, const ViewBoard& after);
```

依据 `BoardOperations::drop_and_refill` 的约定——**列内剩余宝石保持相对顺序**：

- 幸存者自下而上依次落到最下面若干行（第 i 个幸存者 → 倒数第 i 行）；
- 新珠数量 = 该列空洞数，从棋盘正上方（负行号）依次落入；
- 没有空洞的列不产生任何轨迹。

纯函数无副作用、不碰 `GameState`，`--selftest` 直接验证。

### 4.4 GDI+ 生命周期和错误处理

- 启动入口 `src/main.cpp` 不调用 `GdiplusStartup`；`GameView` 自己用成员 `GdiplusSession`
  启动/关闭 GDI+。该成员声明在所有 GDI+ 资源之前，保证字体、路径、位图先于 `GdiplusShutdown` 释放。
- `create` 里调用 `SetProcessDPIAware()`，与旧版外壳的 DPI 处理保持一致。
- `on_button` 调用 `new_game()` 时捕获 `std::exception`（控制器可能在 100 个候选盘都无解时抛
  `std::runtime_error`），用状态栏提示和 `MessageBoxW` 提示玩家重试；原局与撤销记录由控制器保持不变。

### 4.5 交互

- 左键点格：未选中 → 选中（金色脉冲描边）；再点同格 → 取消；点相邻格 → 提交交换；点非相邻格 → 改选。
- 底部自绘“撤销”“新局”按钮（与 `team-work.md` 的 D 岗要求对应）；`Ctrl+Z`、`R` 为快捷键。
- 无效交换：`Bounce` + 底部提示“这两颗宝石交换后不能消除，请重新选择。”。
- 选中、`R`、`Ctrl+Z` 在动画期间被忽略；`F2` 显示格坐标与网格线；`空格` 加速/跳过。

## 5. 绘制

- **双缓冲**：窗口的 `WM_PAINT` 先画到 `Bitmap`，再一次性贴到 DC；`WM_ERASEBKGND` 返回 1 防闪烁。
  窗口和 `--shot` 共用 `paint()`，离屏截图与真实界面一致。
- **宝石图层**：宝石先合成到 `棋盘尺寸 + 24px` 的独立位图，再裁剪到圆角棋盘内贴回。新珠从棋盘
  上方落入时，超出棋盘的部分被那张位图自然裁掉，不依赖 `SetClip` 的坐标语义。
- **字母路径**：宝石上的 R/G/Y/P/B 用 `GraphicsPath::AddString` 预生成轮廓后 `FillPath`，
  不用 `DrawString`——字形路径能正确跟随缩放/消除动画。
- **分层**：背景渐变 → 标题 → 分数/步数卡片 → 棋盘底板 → 36 格 → 宝石图层 → 选中高亮 →
  连击提示 → 撤销/新局按钮 → 底部提示 → 结算遮罩。布局常量集中在 `GameView` 的 `static constexpr`。
- 10 张状态截图由 `gameview_demo --shot shots` 生成，见 `shots/` 与 `docs/test-record.md`。

## 6. 复杂度

| 操作 | 复杂度 | 说明 |
|---|---|---|
| 单帧重绘 | `O(行 × 列)` | 6×6 = 36 个格位，可忽略 |
| 一次 `plan_fall` | `O(行 × 列)` | 逐列扫描幸存者 |
| 一手动画 | `O(级联轮数 × 受影响格数)` | 每轮只补间移动中的宝石 |

## 7. 联调状态

- **真实控制器**：`tests/game_view_integration_tests.cpp` 使用真实 `GameController` +
  `MatchEngine` + `BoardModel`（E 的 `MoveHistory` 用本地 `HistoryStub` 代替），在
  `project-design.md` 的固定棋盘上验证交换、30 分/19 步、显示层一致与 `Ctrl+Z` 撤销。
- **替身独立验收**：`tests/fake_game_actions.*` 实现同一 `GameActions` 契约，供
  `--selftest / --playtest / --shot` 使用；其内部三消逻辑不是 `MatchEngine` 的正式实现。
- **E 的 `MoveHistory`** 在 main 上仍是 TODO，因此正式 `bejeweled` 目标现在能编译，
  但启动时 `new_game()` 会因 `MoveHistory::clear` 抛出而失败；E 合入实现后即可直接运行，
  不需要改 `game_view.cpp`。D 岗的验收不依赖 E，已用替身与联调测试独立覆盖。

## 8. 文件清单

```
include/bejeweled/game_view.hpp         D 的模块头文件（公开/验收接口）
src/game_view.cpp                       D 的实现
tests/fake_game_actions.hpp/.cpp        D 自测用 GameActions 替身（不属于正式模块）
tests/game_view_integration_tests.cpp   D 视图 + 真实 A/B/C 的联调回归
tools/gameview_demo.cpp                 离线自测/演示入口（--selftest / --playtest / --shot）
shots/*.png                             10 张界面截图
docs/gameview-design.md                 本文件
docs/test-record.md                     D 岗测试记录
```
