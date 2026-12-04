#include "bejeweled/demo.hpp"

#include <string_view>

namespace bejeweled {
namespace {

constexpr BoardSnapshot from_rows(const std::array<std::string_view, kBoardSize>& rows) {
    BoardSnapshot board{};
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            board[row][col] = static_cast<Gem>(rows[row][col]);
        }
    }
    return board;
}

constexpr std::array kDemoRefills{Gem::green, Gem::yellow, Gem::purple};

}  // namespace

const BoardSnapshot kDemoBoard = from_rows({"RGYPRG", "GYPRGY", "YBRBGP", "PRBGYR", "RGYPRG", "GYPRGY"});
const std::vector<Cell> kDemoCleared{{2, 1}, {2, 2}, {2, 3}};

DemoGame::DemoGame()
    : board_([this] {
          const auto gem = kDemoRefills[refill_index_];
          refill_index_ = (refill_index_ + 1) % kDemoRefills.size();
          return gem;
      }),
      rules_(board_),
      game_([] { return kDemoBoard; }, rules_) {}

GameActions& DemoGame::game() noexcept {
    return game_;
}

CascadeRounds DemoGame::DemoRules::resolve_swap(const BoardSnapshot& board, Cell first, Cell second) {
    // The teaching fixture exercises the slide 5 move until the general matcher is ready.
    const bool demo_move = (first == kDemoFirst && second == kDemoSecond) ||
                           (first == kDemoSecond && second == kDemoFirst);
    if (board != kDemoBoard || !demo_move) {
        return {};
    }
    const auto swapped = board_.swap(board, first, second);
    return {{kDemoCleared, board_.drop_and_refill(swapped, kDemoCleared)}};
}

bool DemoGame::DemoRules::has_legal_move(const BoardSnapshot& board) const {
    return board == kDemoBoard;
}

}  // namespace bejeweled
