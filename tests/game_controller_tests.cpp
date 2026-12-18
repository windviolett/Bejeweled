#include "bejeweled/game_controller.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace bejeweled;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::logic_error(message);
    }
}

BoardSnapshot make_board(const char (&cells)[kBoardSize * kBoardSize + 1]) {
    BoardSnapshot board{};
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            board[row][col] = static_cast<Gem>(cells[row * kBoardSize + col]);
        }
    }
    return board;
}

const auto initial = make_board("RGYPRG" "GYPRGY" "YBRBGP" "PRBGYR" "RGYPRG" "GYPRGY");
const auto blocked = make_board("RGYPRG" "GYPRGY" "YPRGYP" "PRGYPR" "RGYPRG" "GYPRGY");
constexpr Cell first{2, 2};
constexpr Cell second{3, 2};

// 只提供控制器需要的结果，不依赖其他成员的生成、匹配和撤销实现。
struct RulesStub : MatchRules {
    CascadeRounds result;
    int swap_calls = 0;
    BoardSnapshot input{};

    CascadeRounds resolve_swap(const BoardSnapshot& board, Cell from, Cell to) override {
        check(from == first && to == second, "Unexpected swap coordinates");
        input = board;
        ++swap_calls;
        return result;
    }

    bool has_legal_move(const BoardSnapshot& board) const override {
        return board != blocked;
    }
};

struct HistoryStub : UndoHistory {
    std::vector<GameState> saved;

    void push(const GameState& state) override { saved.push_back(state); }
    void clear() override { saved.clear(); }
    std::optional<GameState> pop() override {
        if (saved.empty()) {
            return std::nullopt;
        }
        const auto previous = saved.back();
        saved.pop_back();
        return previous;
    }
};

void test_cascade_and_undo() {
    RulesStub rules;
    HistoryStub history;
    int attempts = 0;
    GameController game([&] { return ++attempts == 1 ? blocked : initial; }, rules, history);
    game.new_game();
    const GameState start{initial};
    check(attempts == 2 && game.state() == start, "New game must skip unplayable boards");
    check(!game.undo() && game.state() == start, "Empty undo must leave state alone");

    const auto empty = summarize_turn(game.try_swap(first, second));
    check(empty.round_count == 0 && empty.cleared_count == 0 && empty.score_delta == 0,
          "Invalid turn must have a zero summary");
    check(game.state() == start && history.saved.empty(), "Invalid turn changed the game");

    auto final_board = initial;
    final_board[0][0] = Gem::blue;
    rules.result = {
        {{{2, 1}, {2, 2}, {2, 3}}, blocked},
        {{{2, 2}, {3, 2}, {4, 2}, {5, 2}}, final_board},
    };
    const auto rounds = game.try_swap(first, second);
    const auto summary = summarize_turn(rounds);
    check(summary.round_count == 2 && summary.cleared_count == 7 && summary.score_delta == 70,
          "A cell cleared in both rounds must count twice");
    check(rounds.front().board == blocked && rounds.back().board == final_board,
          "View must receive snapshots in order");
    const GameState after{final_board, 70, 19, false};
    check(game.state() == after && history.saved == std::vector<GameState>{start},
          "Cascade must cost one move and save one snapshot");

    rules.result = {{{{2, 1}, {2, 2}, {2, 3}}, blocked}};
    game.try_swap(first, second);
    check(rules.input == final_board && game.state() == GameState{blocked, 100, 18, true},
          "No legal move must end the game with accumulated score");
    const int calls = rules.swap_calls;
    check(game.try_swap(first, second).empty() && rules.swap_calls == calls,
          "Finished game must reject input before resolving");
    check(game.undo() && game.state() == after, "Undo must reopen a finished game");
    check(game.undo() && game.state() == start, "Second undo must restore the initial game");
}

void test_move_limit_and_restart() {
    RulesStub rules;
    HistoryStub history;
    auto candidate = initial;
    int attempts = 0;
    GameController game([&] {
        check(++attempts <= 100, "New game exceeded its retry limit");
        return candidate;
    }, rules, history);
    game.new_game();
    rules.result = {{{{2, 1}, {2, 2}, {2, 3}}, initial}};
    for (int move = 0; move < kMoveLimit; ++move) {
        game.try_swap(first, second);
    }
    const GameState finished{initial, 600, 0, true};
    check(game.state() == finished, "The twentieth valid move must finish the game");

    const auto saved = history.saved;
    candidate = blocked;
    attempts = 0;
    try {
        game.new_game();
        check(false, "Expected restart to fail");
    } catch (const std::runtime_error&) {
        check(attempts == 100 && game.state() == finished && history.saved == saved,
              "Failed restart must preserve state and undo history");
    }
    candidate = initial;
    attempts = 0;
    game.new_game();
    check(game.state() == GameState{initial} && history.saved.empty() && !game.undo(),
          "Restart must reset score, moves, end flag and history");
}
}  // namespace

int main() {
    try {
        test_cascade_and_undo();
        test_move_limit_and_restart();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
