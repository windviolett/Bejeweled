#include "bejeweled/move_history.hpp"

namespace bejeweled {

void MoveHistory::push(const GameState& state) {
    states_.push(state);
}

std::optional<GameState> MoveHistory::pop() {
    if (states_.empty()) {
        return std::nullopt;
    }
    const auto state = states_.top();
    states_.pop();
    return state;
}

void MoveHistory::clear() {
    while (!states_.empty()) {
        states_.pop();
    }
}

}  // namespace bejeweled
