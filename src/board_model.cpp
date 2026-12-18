#include "bejeweled/board_model.hpp"

#include <array>
#include <stdexcept>
#include <utility>

namespace bejeweled {

BoardModel::BoardModel(std::function<Gem()> draw_gem)
    : draw_gem_(std::move(draw_gem)) {}

namespace {

bool forms_three(const BoardSnapshot& board, int r, int c, Gem gem) {
    if (c >= 2 && board[r][c - 1] == gem && board[r][c - 2] == gem) return true;
    if (r >= 2 && board[r - 1][c] == gem && board[r - 2][c] == gem) return true;
    return false;
}

void check_cell(Cell cell) {
    if (cell.row < 0 || cell.row >= kBoardSize ||
        cell.col < 0 || cell.col >= kBoardSize) {
        throw std::out_of_range("cell out of range");
    }
}

}  // namespace

BoardSnapshot BoardModel::make_initial_board() {
    BoardSnapshot board{};
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            Gem gem = draw_gem_();
            while (forms_three(board, r, c, gem)) {
                gem = draw_gem_();
            }
            board[r][c] = gem;
        }
    }
    return board;
}

BoardSnapshot BoardModel::swap(const BoardSnapshot& board, Cell first, Cell second) const {
    check_cell(first);
    check_cell(second);
    BoardSnapshot result = board;
    std::swap(result[first.row][first.col], result[second.row][second.col]);
    return result;
}

BoardSnapshot BoardModel::drop_and_refill(const BoardSnapshot& board,const std::vector<Cell>& cleared) {
    if (cleared.empty()) return board;

    bool marked[kBoardSize][kBoardSize] = {};
    for (const Cell& cell : cleared) {
        check_cell(cell);
        marked[cell.row][cell.col] = true;
    }

    BoardSnapshot result = board;
    for (int c = 0; c < kBoardSize; ++c) {
        std::array<Gem, kBoardSize> column{};
        int count = 0;
        for (int r = kBoardSize - 1; r >= 0; --r) {
            if (!marked[r][c]) column[count++] = result[r][c];
        }
        int write_row = kBoardSize - 1;
        for (int i = 0; i < count; ++i) {
            result[write_row--][c] = column[i];
        }
        for (int r = 0; r <= write_row; ++r) {
            result[r][c] = draw_gem_();
        }
    }
    return result;
}

}  // namespace bejeweled
