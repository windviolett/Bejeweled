"""Undo history for completed, valid turns."""

from .contracts import GameState


class MoveHistory:
    def __init__(self) -> None:
        self._states: list[GameState] = []

    def push(self, state: GameState) -> None:
        self._states.append(state)

    def pop(self) -> GameState | None:
        if not self._states:
            return None
        return self._states.pop()

    def clear(self) -> None:
        self._states.clear()
