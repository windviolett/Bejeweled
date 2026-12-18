// D 岗联调回归：真实 GameController + MatchEngine + BoardModel + GameView。
//
// 不依赖 E 的 MoveHistory 完成情况（用本地 HistoryStub 代替），
// 用设计文档中的固定棋盘验证 D 视图与真实控制器的接口语义一致。
#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"
#include "bejeweled/game_view.hpp"
#include "bejeweled/match_engine.hpp"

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

struct HistoryStub final : UndoHistory {
    std::vector<GameState> saved;
    void push(const GameState& state) override { saved.push_back(state); }
    std::optional<GameState> pop() override {
        if (saved.empty()) return std::nullopt;
        const GameState previous = saved.back();
        saved.pop_back();
        return previous;
    }
    void clear() override { saved.clear(); }
};

BoardSnapshot fixed_board() {
    return BoardSnapshot{{
        {Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green},
        {Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green, Gem::yellow},
        {Gem::yellow, Gem::blue, Gem::red, Gem::blue, Gem::green, Gem::purple},
        {Gem::purple, Gem::red, Gem::blue, Gem::green, Gem::yellow, Gem::red},
        {Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green},
        {Gem::green, Gem::yellow, Gem::purple, Gem::red, Gem::green, Gem::yellow},
    }};
}

void drain(GameView& view, std::uint64_t& t) {
    for (int i = 0; i < 400 && view.animation_running(); ++i) {
        t += 40;
        view.tick(t);
    }
}

}  // namespace

int main() {
    const std::vector<Gem> refill{Gem::green, Gem::yellow, Gem::purple};
    std::size_t refill_pos = 0;
    BoardModel board([&] {
        return refill_pos < refill.size() ? refill[refill_pos++] : Gem::red;
    });
    MatchEngine rules(board);
    HistoryStub history;
    GameController game([&] { return fixed_board(); }, rules, history);
    game.new_game();

    GameView view(game, L"联调检查。");
    std::uint64_t t = 0;
    view.tick(t);
    check(view.displayed_board() == make_view_board(game.state().board),
          "初始显示层 == 模型");

    // 设计文档固定棋盘：交换 (2,2) 与 (3,2)，第 2 行消除三颗蓝宝石。
    view.handle_click(static_cast<int>(GameView::cell_cx(2)),
                      static_cast<int>(GameView::cell_cy(2)));
    view.handle_click(static_cast<int>(GameView::cell_cx(2)),
                      static_cast<int>(GameView::cell_cy(3)));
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

    view.handle_key('Z', true);
    t += 100;
    view.tick(t);
    check(game.state().score == 0 && game.state().moves_left == 20,
          "Ctrl+Z 恢复真实控制器分数与步数");
    check(view.displayed_board() == make_view_board(game.state().board),
          "撤销后显示层 == 模型");

    view.handle_key('Z', true);
    check(game.state().score == 0 && game.state().moves_left == 20,
          "没有历史时撤销不改变状态");

    std::printf("联调回归：%d 项失败\n", failures);
    return failures == 0 ? 0 : 1;
}
