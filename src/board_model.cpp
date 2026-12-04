#include "bejeweled/board_model.hpp"

#include <stdexcept>
#include <utility>

namespace bejeweled {
namespace {

void require_valid_cell(Cell cell) {
    if (cell.row < 0 || cell.row >= kBoardSize || cell.col < 0 || cell.col >= kBoardSize) {
        throw std::out_of_range("Cell is outside the board");
    }
}

}  // namespace

BoardModel::BoardModel(std::function<Gem()> draw_gem) : draw_gem_(std::move(draw_gem)) {}

BoardSnapshot BoardModel::swap(const BoardSnapshot& board, Cell first, Cell second) const {
    require_valid_cell(first);
    require_valid_cell(second);

    auto result = board;
    std::swap(result[first.row][first.col], result[second.row][second.col]);
    return result;
}

BoardSnapshot BoardModel::drop_and_refill(
    const BoardSnapshot& board, const std::vector<Cell>& cleared) {
    if (cleared.empty()) {
        return board;
    }

    std::array<std::array<bool, kBoardSize>, kBoardSize> removed{};
    for (const auto cell : cleared) {
        require_valid_cell(cell);
        removed[cell.row][cell.col] = true;
    }

    auto result = board;
    for (int col = 0; col < kBoardSize; ++col) {
        int write_row = kBoardSize - 1;
        for (int row = kBoardSize - 1; row >= 0; --row) {
            if (!removed[row][col]) {
                result[write_row][col] = board[row][col];
                --write_row;
            }
        }
        for (int row = 0; row <= write_row; ++row) {
            result[row][col] = draw_gem_();
        }
    }
    return result;
}

}  // namespace bejeweled
