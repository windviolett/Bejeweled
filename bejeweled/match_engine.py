"""Starting point for the general match and cascade algorithm."""

from .contracts import BoardOperations, BoardSnapshot, CascadeRound, Cell


class MatchEngine:
    def __init__(self, board: BoardOperations) -> None:
        self._board = board

    def resolve_swap(
        self, board: BoardSnapshot, first: Cell, second: Cell
    ) -> tuple[CascadeRound, ...]:
        # PLACEHOLDER: implement adjacency, matching, and cascade rounds here.
        raise NotImplementedError("General swap resolution is a team task")

    def has_legal_move(self, board: BoardSnapshot) -> bool:
        # PLACEHOLDER: probe adjacent swaps without drawing any new gems.
        raise NotImplementedError("General legal-move detection is a team task")
