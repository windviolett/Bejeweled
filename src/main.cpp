#include <array>
#include <exception>
#include <random>
#include <string_view>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"
#include "bejeweled/game_view.hpp"
#include "bejeweled/lesson.hpp"
#include "bejeweled/match_engine.hpp"
#include "bejeweled/move_history.hpp"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR command, int show_command) {
    using namespace bejeweled;

    try {
        constexpr std::array gems{Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::blue};
        std::mt19937 random_engine{std::random_device{}()};
        std::uniform_int_distribution<int> pick(0, static_cast<int>(gems.size()) - 1);
        const std::string_view mode(command);
        const bool demo = mode == "--demo" || mode == "--cascade";
        const auto& refill = mode == "--cascade" ? lesson::cascade : lesson::refill;
        std::size_t pos = 0;
        BoardModel board([&] {
            if (demo && pos < refill.size()) return refill[pos++];
            return gems[pick(random_engine)];
        });
        MatchEngine rules(board);
        MoveHistory history;
        GameController game([&] {
            if (!demo) return board.make_initial_board();
            pos = 0;
            return lesson::board;
        }, rules, history);
        game.new_game();

        GameView view(game, demo ? L"课件演示    ·    交换第 3 列的第 3、4 行宝石"
                                 : L"依次选择两颗相邻的宝石进行交换。");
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
