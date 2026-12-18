#include "bejeweled/game_controller.hpp"

#include <stdexcept>
#include <utility>

namespace bejeweled {

TurnSummary summarize_turn(const CascadeRounds& rounds) {
    TurnSummary summary;
    summary.round_count = rounds.size();
    for (const auto& round : rounds) {
        // 匹配器已在每轮内去重。同一位置在后续轮次可以再次消除。
        summary.cleared_count += round.cleared.size();
    }
    summary.score_delta = static_cast<int>(summary.cleared_count) * kPointsPerGem;
    return summary;
}

GameController::GameController(
    std::function<BoardSnapshot()> new_board, MatchRules& rules, UndoHistory& history)
    : new_board_(std::move(new_board)), rules_(rules), history_(history) {}

const GameState& GameController::state() const noexcept {
    return state_;
}

void GameController::new_game() {
    constexpr int kMaxAttempts = 100;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        const auto board = new_board_();
        if (rules_.has_legal_move(board)) {
            // 找到可玩的初盘后才清空上一局，其他字段使用 GameState 的默认值。
            history_.clear();
            state_ = GameState{board};
            return;
        }
    }
    throw std::runtime_error("Could not generate a playable board");
}

CascadeRounds GameController::try_swap(Cell first, Cell second) {
    if (state_.finished) {
        return {};
    }
    auto rounds = rules_.resolve_swap(state_.board, first, second);
    if (rounds.empty()) {
        return {};
    }

    // 整手级联只扣一步、保存一次历史。先算完结算条件，再提交新状态。
    GameState next = state_;
    next.board = rounds.back().board;
    next.score += summarize_turn(rounds).score_delta;
    --next.moves_left;
    next.finished = next.moves_left == 0 || !rules_.has_legal_move(next.board);

    history_.push(state_);
    state_ = next;
    return rounds;
}

bool GameController::undo() {
    const auto previous = history_.pop();
    if (!previous) {
        return false;
    }
    state_ = *previous;
    return true;
}

}  // namespace bejeweled
