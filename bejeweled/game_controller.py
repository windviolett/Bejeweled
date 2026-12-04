"""Turn accounting shared by the demo and the eventual full game."""

from collections.abc import Callable

from .contracts import POINTS_PER_GEM, BoardSnapshot, CascadeRound, Cell, GameState, MatchRules
from .move_history import MoveHistory


class GameController:
    def __init__(
        self,
        new_board: Callable[[], BoardSnapshot],
        rules: MatchRules,
        history: MoveHistory,
    ) -> None:
        self._new_board = new_board
        self._rules = rules
        self._history = history
        self.new_game()

    @property
    def state(self) -> GameState:
        return self._state

    def new_game(self) -> None:
        board = self._new_board()
        self._state = GameState(board=board, finished=not self._rules.has_legal_move(board))
        self._history.clear()

    def try_swap(self, first: Cell, second: Cell) -> tuple[CascadeRound, ...]:
        before = self._state
        if before.finished:
            return ()

        rounds = self._rules.resolve_swap(before.board, first, second)
        if not rounds:
            return ()

        board = rounds[-1].board
        moves_left = before.moves_left - 1
        removed = sum(len(round_result.cleared) for round_result in rounds)
        self._state = GameState(
            board=board,
            score=before.score + removed * POINTS_PER_GEM,
            moves_left=moves_left,
            finished=moves_left == 0 or not self._rules.has_legal_move(board),
        )
        self._history.push(before)
        return rounds

    def undo(self) -> bool:
        before = self._history.pop()
        if before is None:
            return False
        self._state = before
        return True
