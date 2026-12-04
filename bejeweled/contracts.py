"""Values and interfaces shared by the game modules."""

from dataclasses import dataclass
from typing import Protocol

Cell = tuple[int, int]
BoardSnapshot = tuple[tuple[str, ...], ...]

MOVE_LIMIT = 20
POINTS_PER_GEM = 10


@dataclass(frozen=True)
class CascadeRound:
    """Unique cleared cells and the full board after this round's refill."""

    cleared: tuple[Cell, ...]
    board: BoardSnapshot


@dataclass(frozen=True)
class GameState:
    board: BoardSnapshot
    score: int = 0
    moves_left: int = MOVE_LIMIT
    finished: bool = False


class BoardOperations(Protocol):
    def swap(self, board: BoardSnapshot, first: Cell, second: Cell) -> BoardSnapshot:
        """Return a new board with two in-bounds cells exchanged."""
        ...

    def drop_and_refill(
        self, board: BoardSnapshot, cleared: tuple[Cell, ...]
    ) -> BoardSnapshot:
        """Remove cells at `cleared`, apply gravity, and refill from the top."""
        ...


class MatchRules(Protocol):
    def resolve_swap(
        self, board: BoardSnapshot, first: Cell, second: Cell
    ) -> tuple[CascadeRound, ...]:
        """Resolve a move, or return an empty tuple for an invalid exchange."""
        ...

    def has_legal_move(self, board: BoardSnapshot) -> bool:
        """Determine whether the current board allows a matching exchange."""
        ...


class GameActions(Protocol):
    @property
    def state(self) -> GameState: ...

    def try_swap(self, first: Cell, second: Cell) -> tuple[CascadeRound, ...]: ...

    def undo(self) -> bool: ...

    def new_game(self) -> None: ...
