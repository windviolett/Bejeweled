#include <iostream>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"
#include "bejeweled/lesson.hpp"
#include "bejeweled/match_engine.hpp"
#include "bejeweled/move_history.hpp"

namespace {
using namespace bejeweled;

void require(bool ok, const char* message) {
    if (!ok) throw std::logic_error(message);
}

void verify_board(const BoardSnapshot& board, std::string_view expected) {
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            require(static_cast<char>(board[r][c]) == expected.at(r * kBoardSize + c),
                    "Unexpected gem or empty cell");
        }
    }
}

void test_cross_and_cascade() {
    auto input = lesson::board;
    input[0][2] = input[1][2] = Gem::blue;
    constexpr std::array cross{Gem::green, Gem::yellow, Gem::purple, Gem::blue, Gem::red};
    std::size_t pos = 0;
    bool cascade = false;
    BoardModel board([&] { return cascade ? lesson::cascade.at(pos++) : cross.at(pos++); });
    MatchEngine rules(board);
    MoveHistory history;
    GameController game([&] { return input; }, rules, history);
    game.new_game();
    auto rounds = game.try_swap({2,2}, {3,2});
    require(rounds.size() == 1 && rounds[0].cleared.size() == 5 && pos == 5,
            "Cross must consume exactly five gems");
    std::set<std::pair<int,int>> cells;
    for (auto cell : rounds[0].cleared) cells.emplace(cell.row, cell.col);
    require(cells == std::set<std::pair<int,int>>{{0,2},{1,2},{2,2},{2,1},{2,3}} &&
            game.state().score == 50 && game.state().moves_left == 19, "Cross counted twice");
    verify_board(game.state().board, "RGYRRG" "GGPPGY" "YYBRGP" "PRRGYR" "RGYPRG" "GYPRGY");
    std::cout << "TC-02 T match: 5 unique cells, 5 refills, 50 points, 19 moves\n";

    input = lesson::board;
    cascade = true;
    pos = 0;
    game.new_game();
    rounds = game.try_swap({2,2}, {3,2});
    const auto summary = summarize_turn(rounds);
    require(summary.round_count == 2 && summary.cleared_count == 6 && summary.score_delta == 60 &&
            rounds[0].cleared.size() == 3 && rounds[1].cleared.size() == 3 && pos == 6 &&
            game.state().score == 60 && game.state().moves_left == 19, "Bad cascade");
    verify_board(rounds[0].board, "RRRGRG" "GGYPGY" "YYPRGP" "PRRGYR" "RGYPRG" "GYPRGY");
    verify_board(game.state().board, "GYPGRG" "GGYPGY" "YYPRGP" "PRRGYR" "RGYPRG" "GYPRGY");
    require(game.undo() && !game.undo() && game.state() == GameState{input},
            "Cascade must have exactly one history entry");
    std::cout << "TC-03 BBB then RRR: 2 rounds, 6 refills, 60 points, 19 moves, both boards verified\n";
}

void test_edges() {
    BoardModel board([]() -> Gem { throw std::logic_error("Unwanted refill"); });
    MatchEngine rules(board);
    MoveHistory history;
    GameController game([] { return lesson::board; }, rules, history);
    game.new_game();
    const auto before = game.state();
    auto reject = [&](Cell a, Cell b) {
        require(game.try_swap(a,b).empty() && game.state() == before && !game.undo(),
                "Rejected swap changed the state or history");
    };
    reject({0,0},{0,1});
    reject({0,0},{1,1});
    reject({0,0},{0,0});
    reject({0,0},{0,2});
    std::cout << "TC-01 no match, diagonal, repeated cell, non-adjacent: unchanged\n";
    for (int i = 0; i < kBoardSize; ++i) {
        reject({0,i},{-1,i});
        reject({5,i},{6,i});
        reject({i,0},{i,-1});
        reject({i,5},{i,6});
        for (int edge : {0,5}) {
            const int j = (i+1) % kBoardSize;
            if (j == 0) continue;
            auto horizontal = board.swap(before.board, {edge,i}, {edge,j});
            auto vertical = board.swap(before.board, {i,edge}, {j,edge});
            require(horizontal[edge][i] == before.board[edge][j] &&
                    horizontal[edge][j] == before.board[edge][i] &&
                    vertical[i][edge] == before.board[j][edge] &&
                    vertical[j][edge] == before.board[i][edge], "Wrong edge exchange");
        }
    }
    std::cout << "TC-04 all 20 edge pairs exchanged, 24 out-of-board inputs rejected\n";
}
}  // namespace

int main() {
    try {
        test_edges();
        test_cross_and_cascade();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
