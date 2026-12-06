#pragma once

#include <functional>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class BoardModel final : public BoardOperations {
public:
    explicit BoardModel(std::function<Gem()> draw_gem);

    // 生成填满且无初始三连的候选盘。
    BoardSnapshot make_initial_board();

    BoardSnapshot swap(const BoardSnapshot& board, Cell first, Cell second) const override;
    BoardSnapshot drop_and_refill(
        const BoardSnapshot& board, const std::vector<Cell>& cleared) override;

private:
    std::function<Gem()> draw_gem_;
};

}  // namespace bejeweled
