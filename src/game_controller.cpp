#include "bejeweled/game_controller.hpp"

#include <stdexcept>
#include <utility>

namespace bejeweled {

TurnSummary summarize_turn([[maybe_unused]] const CascadeRounds& rounds) {
    // TODO(C) 统计轮数，累加各轮 cleared 的元素个数，再按每颗 kPointsPerGem 分计算本手得分。
    // 空记录返回全零的 TurnSummary。
    throw std::logic_error("Implement summarize_turn");
}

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
    // 有效时保存旧状态，用 summarize_turn 的得分增量更新分数，每手扣一步。
    // 根据剩余步数和最终棋盘的合法走法判断是否结束。
    throw std::logic_error("Implement GameController::try_swap");
}

bool GameController::undo() {
    // TODO(C) 从 UndoHistory 弹出一条快照。空栈返回 false，否则恢复完整 GameState。
    throw std::logic_error("Implement GameController::undo");
}

}  // namespace bejeweled
