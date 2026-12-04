"""Two-dimensional board operations and an injectable refill source."""

from collections.abc import Callable

from .contracts import BoardSnapshot, Cell


class BoardModel:
    def __init__(self, draw_gem: Callable[[], str]) -> None:
        self._draw_gem = draw_gem

    def swap(self, board: BoardSnapshot, first: Cell, second: Cell) -> BoardSnapshot:
        self._check_cell(board, first)
        self._check_cell(board, second)
        cells = [list(row) for row in board]
        first_row, first_col = first
        second_row, second_col = second
        cells[first_row][first_col] = board[second_row][second_col]
        cells[second_row][second_col] = board[first_row][first_col]
        return tuple(tuple(row) for row in cells)

    def drop_and_refill(
        self, board: BoardSnapshot, cleared: tuple[Cell, ...]
    ) -> BoardSnapshot:
        if not cleared:
            return board

        removed = set(cleared)
        for cell in removed:
            self._check_cell(board, cell)

        row_count = len(board)
        cells = [list(row) for row in board]
        for col in range(len(board[0])):
            survivors = [board[row][col] for row in range(row_count) if (row, col) not in removed]
            refills = [self._draw_gem() for _ in range(row_count - len(survivors))]
            for row, gem in enumerate(refills + survivors):
                cells[row][col] = gem

        return tuple(tuple(row) for row in cells)

    @staticmethod
    def _check_cell(board: BoardSnapshot, cell: Cell) -> None:
        row, col = cell
        if not (0 <= row < len(board) and 0 <= col < len(board[row])):
            raise IndexError(f"Cell is outside the board: {cell}")
