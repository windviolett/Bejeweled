// D 岗开发 / 演示 / 自测外壳（不属于正式入口；正式入口是 src/main.cpp）。
//
//   gameview_demo --selftest        纯函数 + 替身 + 视图交互自检
//   gameview_demo --playtest        整局回放：逐手校验"动画播完显示层 == 模型"
//   gameview_demo --shot <目录>     用虚拟时间离屏渲染 10 张状态截图
//
// 正式窗口由 C 的 main.cpp 创建，GameView 通过 create()/run() 接入同一个控制器。
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <windows.h>
#include <shellapi.h>

#include "bejeweled/game_view.hpp"
#include "fake_game_actions.hpp"

using namespace bejeweled;

namespace {

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        ++g_failures;
        std::printf("  [FAIL] %s\n", what);
    } else {
        std::printf("  [ ok ] %s\n", what);
    }
}

bool nearly(double a, double b) { return std::abs(a - b) < 1e-9; }

bool all_valid_gems(const BoardSnapshot& board) {
    for (const auto& row : board) {
        for (Gem gem : row) {
            switch (gem) {
                case Gem::red:
                case Gem::green:
                case Gem::yellow:
                case Gem::purple:
                case Gem::blue:
                    break;
                default:
                    return false;
            }
        }
    }
    return true;
}

bool all_valid_gems(const ViewBoard& board) {
    for (const auto& row : board) {
        for (ViewGem gem : row) {
            if (gem == ViewGem::empty) return false;
        }
    }
    return true;
}

void drain(GameView& view, std::uint64_t& t) {
    for (int i = 0; i < 400 && view.animation_running(); ++i) {
        t += 40;
        view.tick(t);
    }
}

// ---------------------------------------------------------------------------
// --selftest
// ---------------------------------------------------------------------------
void run_selftest() {
    std::printf("== 纯函数：cell_at ==\n");
    Cell c{};
    check(GameView::cell_at(GameView::kBoardX, GameView::kBoardY, &c) && c.row == 0 && c.col == 0,
          "左上角落点映射到 (0,0)");
    check(GameView::cell_at(GameView::kBoardX + GameView::kCell * 6 - 1,
                            GameView::kBoardY + GameView::kCell * 6 - 1, &c) &&
              c.row == 5 && c.col == 5,
          "右下角落点映射到 (5,5)");
    check(!GameView::cell_at(GameView::kBoardX - 1, GameView::kBoardY, &c),
          "棋盘左边界外返回 false");
    check(!GameView::cell_at(0, 0, &c), "棋盘外坐标返回 false");
    check(GameView::cell_at(GameView::kBoardX + GameView::kCell * 3 + 2,
                            GameView::kBoardY + GameView::kCell * 4 + 2, &c) &&
              c.row == 4 && c.col == 3,
          "格内任意点稳定映射到 (4,3)");

    std::printf("== 纯函数：plan_fall ==\n");
    ViewBoard holes{};
    for (int r = 0; r < kBoardSize; ++r)
        for (int cc = 0; cc < kBoardSize; ++cc)
            holes[r][cc] = static_cast<ViewGem>(1 + (r + cc) % 5);
    holes[3][0] = ViewGem::empty;
    ViewBoard after = holes;
    // 第 0 列：0..2 与 4,5 为幸存者，补珠 1 颗落在第 0 行
    after[3][0] = after[2][0];
    after[2][0] = after[1][0];
    after[1][0] = after[0][0];
    after[0][0] = ViewGem::red;

    const std::vector<GemMotion> plan = plan_fall(holes, after);
    check(plan.size() == 6, "单列一个空洞产生 6 条轨迹（5 幸存者 + 1 新珠）");
    bool saw_shift = false;
    bool saw_new = false;
    for (const GemMotion& m : plan) {
        if (m.col == 0 && nearly(m.rowFrom, 2.0) && nearly(m.rowTo, 3.0)) saw_shift = true;
        if (m.col == 0 && nearly(m.rowFrom, -1.0) && nearly(m.rowTo, 0.0)) saw_new = true;
    }
    check(saw_shift, "空洞上方的宝石下移一行");
    check(saw_new, "新珠从棋盘上方第 -1 行落入第 0 行");

    const std::vector<GemMotion> none = plan_fall(after, after);
    check(none.empty(), "无空洞时不产生任何轨迹");

    std::printf("== 替身引擎：交换 / 计分 / 撤销 ==\n");
    FakeGameActions actions;
    check(actions.find_legal_move(nullptr, nullptr), "初盘存在合法走法");
    check(all_valid_gems(actions.state().board), "初盘填满（全部是五种宝石之一）");
    check(actions.state().finished == false, "开局未结束");

    Cell a{};
    Cell b{};
    check(actions.find_legal_move(&a, &b), "能找到一组合法交换");

    const GameState before = actions.state();
    const CascadeRounds rounds = actions.try_swap(a, b);
    check(!rounds.empty(), "合法交换返回非空级联");
    check(actions.state().moves_left == before.moves_left - 1, "合法交换只扣一步");
    check(actions.state().score > before.score, "合法交换累加分数");

    int cleared = 0;
    for (const CascadeRound& round : rounds) cleared += static_cast<int>(round.cleared.size());
    check(actions.state().score == before.score + cleared * FakeGameActions::kScorePerGem,
          "得分 = 消除颗数 × 10");

    bool filled = true;
    for (const CascadeRound& round : rounds) {
        if (!all_valid_gems(round.board)) filled = false;
    }
    check(filled, "每轮结果的棋盘都已补满");

    // 找一组必然无效的交换：交换后不产生三连
    int invalid_tried = 0;
    bool invalid_ok = false;
    for (int r = 0; r < kBoardSize && !invalid_ok; ++r) {
        for (int cc = 0; cc + 1 < kBoardSize && !invalid_ok; ++cc) {
            const GameState snapshot = actions.state();
            const CascadeRounds probe = actions.try_swap(Cell{r, cc}, Cell{r, cc + 1});
            if (probe.empty()) {
                invalid_ok = snapshot == actions.state();
                ++invalid_tried;
            } else {
                actions.undo();
            }
        }
    }
    check(invalid_tried > 0 && invalid_ok, "无效交换不动棋盘、分数和步数");

    std::printf("== 替身引擎：撤销 ==\n");
    Cell ua{};
    Cell ub{};
    if (actions.find_legal_move(&ua, &ub)) {
        const GameState pre = actions.state();
        actions.try_swap(ua, ub);
        check(actions.undo(), "有效手之后可以撤销");
        check(actions.state() == pre, "撤销完整恢复棋盘 / 分数 / 步数");
    } else {
        check(false, "撤销用例需要一步合法走法");
    }

    std::printf("== 视图：输入锁定 / 显示层 / 结算 / 重开 ==\n");
    FakeGameActions game;
    GameView view(game, L"依次选择两颗相邻的宝石进行交换。");
    std::uint64_t t = 0;
    view.tick(t);

    Cell first{};
    Cell second{};
    check(game.find_legal_move(&first, &second), "视图用例：能找到合法走法");
    view.handle_click(static_cast<int>(GameView::cell_cx(first.col)),
                      static_cast<int>(GameView::cell_cy(first.row)));
    view.handle_click(static_cast<int>(GameView::cell_cx(second.col)),
                      static_cast<int>(GameView::cell_cy(second.row)));
    check(view.animation_running(), "有效交换后开始播放动画");

    const int moves_after_submit = game.state().moves_left;
    view.handle_click(static_cast<int>(GameView::cell_cx(first.col)),
                      static_cast<int>(GameView::cell_cy(first.row)));
    view.handle_click(static_cast<int>(GameView::cell_cx(second.col)),
                      static_cast<int>(GameView::cell_cy(second.row)));
    view.handle_key('R', false);
    view.handle_key('Z', true);
    check(game.state().moves_left == moves_after_submit,
          "动画期间点击、R、Ctrl+Z 都不会改变模型");

    drain(view, t);
    check(!view.animation_running(), "动画在有限帧内结束");
    check(view.displayed_board() == make_view_board(game.state().board),
          "动画结束后显示层 == 模型");
    check(all_valid_gems(view.displayed_board()), "动画结束后显示层没有空洞");

    game.set_moves_left(1);
    Cell last_a{};
    Cell last_b{};
    if (game.find_legal_move(&last_a, &last_b)) {
        view.handle_click(static_cast<int>(GameView::cell_cx(last_a.col)),
                          static_cast<int>(GameView::cell_cy(last_a.row)));
        view.handle_click(static_cast<int>(GameView::cell_cx(last_b.col)),
                          static_cast<int>(GameView::cell_cy(last_b.row)));
        drain(view, t);
        check(game.state().finished, "最后一手后模型标记结束");
        check(view.overlay_visible(), "动画播完后显示结算界面");

        view.handle_key('R', false);
        t += 100;
        view.tick(t);
        check(!view.overlay_visible(), "重开后结算界面消失");
        check(view.displayed_board() == make_view_board(game.state().board),
              "重开后显示层 == 模型");
        check(game.state().moves_left == kMoveLimit && game.state().score == 0,
              "重开后分数和步数复位");
    } else {
        check(false, "结算用例需要一步合法走法");
    }

    std::printf("\n%s：%d 项失败\n", g_failures == 0 ? "通过" : "未通过", g_failures);
}

// ---------------------------------------------------------------------------
// --shot
// ---------------------------------------------------------------------------
void capture_showcase(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);

    FakeGameActions actions;
    GameView view(actions, L"依次选择两颗相邻的宝石进行交换。");

    const std::wstring prefix = dir + L"\\";
    constexpr int w = GameView::kClientWidth;
    constexpr int h = GameView::kClientHeight;

    std::uint64_t t = 0;
    view.tick(t);
    view.capture_shot(prefix + L"01-idle.png", w, h);

    // 选中态
    Cell picked{2, 2};
    view.handle_click(static_cast<int>(GameView::cell_cx(picked.col)),
                      static_cast<int>(GameView::cell_cy(picked.row)));
    t += 120;
    view.tick(t);
    view.capture_shot(prefix + L"02-selected.png", w, h);

    // 合法交换：交换动画中段
    Cell a{};
    Cell b{};
    if (!actions.find_legal_move(&a, &b)) return;
    view.handle_click(static_cast<int>(GameView::cell_cx(a.col)),
                      static_cast<int>(GameView::cell_cy(a.row)));
    view.handle_click(static_cast<int>(GameView::cell_cx(b.col)),
                      static_cast<int>(GameView::cell_cy(b.row)));
    t += 60;
    view.tick(t);
    view.capture_shot(prefix + L"03-swap.png", w, h);

    // 消除阶段
    t += 120;
    view.tick(t);  // 交换结束 -> Clear
    t += 85;
    view.tick(t);
    view.capture_shot(prefix + L"04-clear.png", w, h);

    // 下落阶段
    t += 120;
    view.tick(t);  // Clear 结束 -> Fall
    t += 110;
    view.tick(t);
    view.capture_shot(prefix + L"05-fall.png", w, h);

    // 一整手结束后的稳定棋盘
    drain(view, t);
    view.capture_shot(prefix + L"06-settled.png", w, h);

    // 结算界面：把步数压到 1，再走一手
    actions.set_moves_left(1);
    if (actions.find_legal_move(&a, &b)) {
        view.handle_click(static_cast<int>(GameView::cell_cx(a.col)),
                          static_cast<int>(GameView::cell_cy(a.row)));
        view.handle_click(static_cast<int>(GameView::cell_cx(b.col)),
                          static_cast<int>(GameView::cell_cy(b.row)));
        drain(view, t);
        view.capture_shot(prefix + L"07-over.png", w, h);
    } else {
        std::printf("警告：稳定棋盘没有合法走法，跳过结算截图\n");
    }

    // ---- 可复现的级联用例：固定初盘 + 固定补珠序列 ----
    // 初盘（交换 (1,2) 与 (2,2) 后在第 2 行形成 R R R）；
    // 补珠序列 G,G 会让第 0、1 列在第二轮再消一次，用来演示连击提示。
    const BoardSnapshot crafted = {{
        {Gem::green, Gem::green, Gem::yellow, Gem::blue, Gem::purple, Gem::red},
        {Gem::green, Gem::green, Gem::red, Gem::red, Gem::yellow, Gem::blue},
        {Gem::red, Gem::red, Gem::purple, Gem::yellow, Gem::blue, Gem::purple},
        {Gem::blue, Gem::purple, Gem::yellow, Gem::green, Gem::red, Gem::yellow},
        {Gem::yellow, Gem::green, Gem::blue, Gem::purple, Gem::green, Gem::blue},
        {Gem::purple, Gem::yellow, Gem::green, Gem::blue, Gem::purple, Gem::red},
    }};
    actions.load_board(crafted, {Gem::green, Gem::green, Gem::yellow});
    view.sync_from_model();
    view.tick(t);
    view.capture_shot(prefix + L"08-crafted-board.png", w, h);

    view.handle_click(static_cast<int>(GameView::cell_cx(2)),
                      static_cast<int>(GameView::cell_cy(1)));
    view.handle_click(static_cast<int>(GameView::cell_cx(2)),
                      static_cast<int>(GameView::cell_cy(2)));
    // 20ms 一帧推进到第二轮消除，此时应出现"连击 ×2"
    for (int i = 0; i < 33 && view.animation_running(); ++i) {
        t += 20;
        view.tick(t);
    }
    view.capture_shot(prefix + L"09-combo.png", w, h);

    drain(view, t);
    view.capture_shot(prefix + L"10-cascade-settled.png", w, h);

    std::printf("截图已写入 %ls\n", dir.c_str());
}

// ---------------------------------------------------------------------------
// --playtest：整局回归，逐手校验"动画播完后显示层 == 模型"
// ---------------------------------------------------------------------------
void run_playtest(int max_turns) {
    FakeGameActions actions;
    GameView view(actions, L"整局回放。");
    std::uint64_t t = 0;
    view.tick(t);

    int played = 0;
    int failures = 0;

    while (!actions.state().finished && played < max_turns) {
        Cell a{};
        Cell b{};
        if (!actions.find_legal_move(&a, &b)) break;

        view.handle_click(static_cast<int>(GameView::cell_cx(a.col)),
                          static_cast<int>(GameView::cell_cy(a.row)));
        view.handle_click(static_cast<int>(GameView::cell_cx(b.col)),
                          static_cast<int>(GameView::cell_cy(b.row)));

        int guard = 0;
        while (view.animation_running() && guard++ < 400) {
            t += 40;
            view.tick(t);
        }
        if (view.animation_running()) {
            std::printf("  [FAIL] 第 %d 手动画没有在 400 帧内结束\n", played + 1);
            ++failures;
            break;
        }
        // 动画播完后，显示层必须回到模型状态
        if (view.displayed_board() != make_view_board(actions.state().board)) {
            std::printf("  [FAIL] 第 %d 手结束后显示层与模型不一致\n", played + 1);
            ++failures;
            break;
        }
        if (!all_valid_gems(view.displayed_board())) {
            std::printf("  [FAIL] 第 %d 手结束后棋盘出现空洞\n", played + 1);
            ++failures;
            break;
        }
        ++played;
    }

    const bool reached_over = actions.state().finished;
    const int final_score = actions.state().score;
    const int final_moves = actions.state().moves_left;

    // 结算后重开，视图必须完全复位
    if (reached_over) {
        if (!view.overlay_visible()) {
            std::printf("  [FAIL] 结算时没有显示结算界面\n");
            ++failures;
        }
        view.handle_key('R', false);
        t += 100;
        view.tick(t);
        if (view.displayed_board() != make_view_board(actions.state().board) ||
            view.overlay_visible()) {
            std::printf("  [FAIL] 重开后视图没有复位\n");
            ++failures;
        }
        if (actions.state().moves_left != kMoveLimit || actions.state().score != 0 ||
            actions.state().finished) {
            std::printf("  [FAIL] 重开后模型没有复位\n");
            ++failures;
        }
    }

    std::printf("== 整局回放 ==\n");
    std::printf("  进行了 %d 手，%s\n", played, failures == 0 ? "显示层与模型始终一致" : "存在问题");
    std::printf("  %s，最终分数 %d，剩余步数 %d\n", reached_over ? "已结算" : "未结算", final_score,
                final_moves);
    if (failures == 0) std::printf("  通过\n");
    g_failures += failures;
}

}  // namespace

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    int exit_code = 0;
    if (argc >= 2 && std::wstring(argv[1]) == L"--selftest") {
        run_selftest();
        exit_code = g_failures == 0 ? 0 : 1;
    } else if (argc >= 2 && std::wstring(argv[1]) == L"--playtest") {
        run_playtest(80);
        exit_code = g_failures == 0 ? 0 : 1;
    } else if (argc >= 2 && std::wstring(argv[1]) == L"--shot") {
        const std::wstring dir = (argc >= 3) ? argv[2] : L"shots";
        capture_showcase(dir);
    } else {
        std::printf("用法：gameview_demo --selftest | --playtest | --shot <目录>\n");
        exit_code = 1;
    }

    if (argv != nullptr) LocalFree(argv);
    return exit_code;
}
