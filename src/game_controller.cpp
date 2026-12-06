#include "bejeweled/game_controller.hpp"

#include <stdexcept>
#include <utility>

namespace bejeweled {

GameController::GameController(
    std::function<BoardSnapshot()> new_board, MatchRules& rules, UndoHistory& history)
    : new_board_(std::move(new_board)), rules_(rules), history_(history) {}

const GameState& GameController::state() const noexcept {
    return state_;
}

void GameController::new_game() {
    // TODO(C) 向棋盘工厂取候选盘，用 has_legal_move 筛出有解的初盘，再重置分数、步数及历史。
    // 有限次尝试后仍找不到有解盘时，报告失败并保留原局。
    throw std::logic_error("Implement GameController::new_game");
}

CascadeRounds GameController::try_swap([[maybe_unused]] Cell first, [[maybe_unused]] Cell second) {
    // TODO(C) 结束状态或无效交换返回空结果，保持状态和历史。
    // 有效时保存旧状态，每颗消除宝石计分一次，每手扣一步，依据最终棋盘判断是否结束。
    throw std::logic_error("Implement GameController::try_swap");
}

bool GameController::undo() {
    // TODO(C) 从 UndoHistory 弹出一条快照。空栈返回 false，否则恢复完整 GameState。
    throw std::logic_error("Implement GameController::undo");
}

}  // namespace bejeweled
