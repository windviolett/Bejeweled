#include <array>
#include <exception>
#include <random>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"
#include "bejeweled/game_view.hpp"
#include "bejeweled/match_engine.hpp"
#include "bejeweled/move_history.hpp"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show_command) {
    using namespace bejeweled;

    try {
        constexpr std::array gems{Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::blue};
        std::mt19937 random_engine{std::random_device{}()};
        std::uniform_int_distribution<int> pick(0, static_cast<int>(gems.size()) - 1);
        BoardModel board([&] { return gems[pick(random_engine)]; });
        MatchEngine rules(board);
        MoveHistory history;
        GameController game([&board] { return board.make_initial_board(); }, rules, history);
        game.new_game();

        GameView view(game, L"依次选择两颗相邻的宝石进行交换。");
        if (!view.create(instance)) {
            MessageBoxW(nullptr, L"无法创建游戏窗口。", L"宝石消消乐", MB_OK | MB_ICONERROR);
            return 1;
        }
        return view.run(show_command);
    } catch (const std::exception& error) {
        MessageBoxA(nullptr, error.what(), "Game error", MB_OK | MB_ICONERROR);
        return 1;
    }
}
