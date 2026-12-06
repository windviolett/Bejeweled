#include "bejeweled/move_history.hpp"

#include <stdexcept>

namespace bejeweled {

void MoveHistory::push([[maybe_unused]] const GameState& state) {
    // TODO(E) 按值保存快照，调用方之后修改自己的 GameState 时保持栈中副本。
    throw std::logic_error("Implement MoveHistory::push");
}

std::optional<GameState> MoveHistory::pop() {
    // TODO(E) 空栈返回 std::nullopt，否则取出栈顶快照并移除这一条。
    throw std::logic_error("Implement MoveHistory::pop");
}

void MoveHistory::clear() {
    // TODO(E) 清空上一局的撤销记录。
    throw std::logic_error("Implement MoveHistory::clear");
}

}  // namespace bejeweled
