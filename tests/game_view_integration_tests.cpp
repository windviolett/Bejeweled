// 用正式五个模块联调。只替换初盘和补珠数据，不替换游戏规则或撤销栈。
#include <cstdint>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <string_view>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"
#include "bejeweled/game_view.hpp"
#include "bejeweled/lesson.hpp"
#include "bejeweled/match_engine.hpp"
#include "bejeweled/move_history.hpp"

using namespace bejeweled;

namespace {

int failures = 0;

void check(bool condition, const char* what) {
    if (condition) {
        std::printf("  [ ok ] %s\n", what);
    } else {
        ++failures;
        std::printf("  [FAIL] %s\n", what);
    }
}

void click(GameView& view, Cell cell) {
    view.handle_click(static_cast<int>(GameView::cell_cx(cell.col)),
                      static_cast<int>(GameView::cell_cy(cell.row)));
}

void drain(GameView& view, std::uint64_t& t) {
    for (int i = 0; i < 400 && view.animation_running(); ++i) {
        t += 40;
        view.tick(t);
    }
}

// 额外走完一局，使用 A 的真实初盘生成器。按行优先顺序寻找第一手有效交换。
void play_full_game() {
    std::mt19937 random(2026);
    constexpr std::array gems{Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::blue};
    BoardModel board([&] { return gems[random() % gems.size()]; });
    MatchEngine rules(board);
    MoveHistory history;
    GameController game([&] { return board.make_initial_board(); }, rules, history);
    game.new_game();
    GameView view(game, L"");
    std::uint64_t t = 0;
    GameState previous;
    int turns = 0;
    while (!game.state().finished && turns < kMoveLimit) {
        previous = game.state();
        bool moved = false;
        for (int i = 0; i < kBoardSize * kBoardSize && !moved; ++i) {
            Cell a{i / kBoardSize, i % kBoardSize};
            for (Cell b : {Cell{a.row,a.col+1}, Cell{a.row+1,a.col}}) {
                if (b.row >= kBoardSize || b.col >= kBoardSize) continue;
                click(view, a);
                click(view, b);
                if (game.state().moves_left != previous.moves_left) {
                    moved = true;
                    break;
                }
                view.skip_animation();
            }
        }
        drain(view, t);
        if (!moved || view.animation_running() || game.state().score <= previous.score ||
            game.state().moves_left != previous.moves_left - 1 ||
            view.displayed_board() != make_view_board(game.state().board)) {
            check(false, "整局回放的回合结果异常");
            return;
        }
        ++turns;
    }
    std::printf("五模块整局回放：%d 手，%d 分，剩 %d 步\n",
                turns, game.state().score, game.state().moves_left);
    check(view.overlay_visible() && game.state().finished &&
          (game.state().moves_left == 0 || !rules.has_legal_move(game.state().board)),
          "正常结算并显示结算界面");
    view.handle_key('Z', true);
    check(!view.overlay_visible() && game.state() == previous &&
          view.displayed_board() == make_view_board(previous.board),
          "结算后撤销，恢复最后一手之前的棋盘和状态");
}

}  // namespace

int main(int argc, char** argv) {
    const bool screenshots = argc == 2 && std::string_view(argv[1]) == "--capture";
    const auto* refill = &lesson::refill;
    std::size_t refill_pos = 0;
    BoardModel board([&] {
        if (refill_pos >= refill->size()) throw std::logic_error("Unexpected refill");
        return (*refill)[refill_pos++];
    });
    MatchEngine rules(board);
    MoveHistory history;
    GameController game([&] {
        refill_pos = 0;
        return lesson::board;
    }, rules, history);
    game.new_game();

    GameView view(game, L"课件演示    ·    交换第 3 列的第 3、4 行宝石");
    std::uint64_t t = 0;
    view.tick(t);
    check(view.displayed_board() == make_view_board(game.state().board),
          "初始显示层 == 模型");

    const auto initial = game.state();
    if (screenshots) {
        view.capture_shot(L"shots/11-lesson.png", GameView::kClientWidth, GameView::kClientHeight);
        view.handle_key(VK_F2, false);
        view.capture_shot(L"shots/12-grid.png", GameView::kClientWidth, GameView::kClientHeight);
        view.handle_key(VK_F2, false);
    }
    click(view, {0,0});
    click(view, {0,1});
    drain(view, t);
    check(!view.animation_running() && game.state() == initial && refill_pos == 0 &&
          view.displayed_board() == make_view_board(initial.board) && !game.undo(),
          "TC-01 无效交换回弹，状态、补珠和撤销栈不变");

    // 第 3 行形成 BBB，按列补 G、Y、P。
    click(view, {2,2});
    click(view, {3,2});
    check(view.animation_running(), "真实控制器下有效交换启动动画");

    const GameState mid_state = game.state();
    view.handle_key('R', false);
    view.handle_key('Z', true);
    check(game.state() == mid_state, "动画期间 R / Ctrl+Z 不改变真实控制器状态");

    drain(view, t);
    check(view.displayed_board() == make_view_board(game.state().board),
          "动画播完后显示层 == 模型");
    check(game.state().score == 30, "固定棋盘一手得 30 分");
    check(game.state().moves_left == 19, "固定棋盘一手只扣 1 步");
    check(game.state().finished == false, "一手后游戏尚未结束");

    const auto first = game.state();
    click(view, {0,4});
    click(view, {0,5});
    drain(view, t);
    check(game.state().score == 60 && game.state().moves_left == 18 && refill_pos == 6,
          "第二次有效交换累积至 60 分、18 步");
    view.handle_key('Z', true);
    check(game.state() == first && view.displayed_board() == make_view_board(first.board),
          "TC-05 Ctrl+Z 撤销后恢复全部状态和画面");
    view.handle_click(140, 630);
    check(game.state() == initial && view.displayed_board() == make_view_board(initial.board),
          "TC-06 再点击撤销，回到初盘");
    view.handle_key('Z', true);
    check(game.state() == initial, "TC-07 没有历史时撤销不改变状态");

    refill = &lesson::cascade;
    view.handle_key('R', false);
    click(view, {2,2});
    click(view, {3,2});
    drain(view, t);
    check(!view.animation_running() && refill_pos == 6 && game.state().score == 60 &&
          game.state().moves_left == 19 && view.displayed_board() == make_view_board(game.state().board),
          "TC-03 两轮级联 60 分只扣一步，画面与模型一致");
    if (screenshots) {
        view.capture_shot(L"shots/13-cascade.png", GameView::kClientWidth, GameView::kClientHeight);
    }
    view.handle_click(370, 630);
    check(game.state() == initial && !game.undo() && refill_pos == 0 &&
          view.displayed_board() == make_view_board(initial.board),
          "TC-08 重开恢复初盘、补珠序列和步数，清空历史");

    play_full_game();
    std::printf("联调回归：%d 项失败\n", failures);
    return failures == 0 ? 0 : 1;
}
