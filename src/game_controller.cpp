#include "bejeweled/game_controller.hpp"

#include <utility>

namespace bejeweled {

GameController::GameController(std::function<BoardSnapshot()> new_board, MatchRules& rules)
    : new_board_(std::move(new_board)), rules_(rules) {
    new_game();
}

const GameState& GameController::state() const noexcept {
    return state_;
}

void GameController::new_game() {
    const auto board = new_board_();
    state_ = {board, 0, kMoveLimit, !rules_.has_legal_move(board)};
    history_.clear();
}

CascadeRounds GameController::try_swap(Cell first, Cell second) {
    if (state_.finished) {
        return {};
    }

    auto rounds = rules_.resolve_swap(state_.board, first, second);
    if (rounds.empty()) {
        return {};
    }

    int score = state_.score;
    for (const auto& round : rounds) {
        score += static_cast<int>(round.cleared.size()) * kPointsPerGem;
    }
    const auto& board = rounds.back().board;
    const int moves_left = state_.moves_left - 1;
    const GameState next{board, score, moves_left, moves_left == 0 || !rules_.has_legal_move(board)};
    history_.push(state_);
    state_ = next;
    return rounds;
}

bool GameController::undo() {
    const auto before = history_.pop();
    if (!before) {
        return false;
    }
    state_ = *before;
    return true;
}

}  // namespace bejeweled
