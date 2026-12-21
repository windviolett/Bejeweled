#include "bejeweled/move_history.hpp"

namespace bejeweled {
void MoveHistory::push(const GameState& state) {
    states_.push(state);
}
std::optional<GameState> MoveHistory::pop() {
    if (states_.empty()) {
        return std::nullopt;
    }
    GameState previous = states_.top();
    states_.pop();
    return previous;
}
// 删除所有历史状态
void MoveHistory::clear() {
    while (!states_.empty()) {
        states_.pop();
    }
}

}  