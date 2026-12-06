#include "bejeweled/board_model.hpp"

#include <stdexcept>
#include <utility>

namespace bejeweled {

BoardModel::BoardModel(std::function<Gem()> draw_gem) : draw_gem_(std::move(draw_gem)) {}

BoardSnapshot BoardModel::make_initial_board() {
    // TODO(A) 逐格填满候选盘。若当前宝石与左侧或上方两格构成三连，改用允许的类型。
    throw std::logic_error("Implement BoardModel::make_initial_board");
}

BoardSnapshot BoardModel::swap(
    [[maybe_unused]] const BoardSnapshot& board,
    [[maybe_unused]] Cell first,
    [[maybe_unused]] Cell second) const {
    // TODO(A) 先验证两组坐标，越界时抛出 std::out_of_range。返回交换后的棋盘副本。
    throw std::logic_error("Implement BoardModel::swap");
}

BoardSnapshot BoardModel::drop_and_refill(
    [[maybe_unused]] const BoardSnapshot& board,
    [[maybe_unused]] const std::vector<Cell>& cleared) {
    // TODO(A) 验证并标记消除格，按列保序下落，再用 draw_gem_ 从上到下补满空格。
    // 空列表保持原盘与补珠序列。相同坐标只清除和补充一次。
    throw std::logic_error("Implement BoardModel::drop_and_refill");
}

}  // namespace bejeweled
