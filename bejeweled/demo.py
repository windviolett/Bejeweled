"""Fixed-board demo based on slide 5 of the project brief."""

from itertools import cycle

from .board_model import BoardModel
from .contracts import BoardOperations, BoardSnapshot, CascadeRound, Cell
from .game_controller import GameController
from .move_history import MoveHistory

DEMO_BOARD: BoardSnapshot = (
    tuple("RGYPRG"),
    tuple("GYPRGY"),
    tuple("YBRBGP"),
    tuple("PRBGYR"),
    tuple("RGYPRG"),
    tuple("GYPRGY"),
)
DEMO_SWAP = ((2, 2), (3, 2))
DEMO_CLEARED = ((2, 1), (2, 2), (2, 3))


class DemoMatchEngine:
    """Scripted test double that accepts the slide's one example exchange."""

    def __init__(self, board: BoardOperations) -> None:
        self._board = board

    def resolve_swap(
        self, board: BoardSnapshot, first: Cell, second: Cell
    ) -> tuple[CascadeRound, ...]:
        if board != DEMO_BOARD or (first, second) not in (DEMO_SWAP, DEMO_SWAP[::-1]):
            return ()
        swapped = self._board.swap(board, first, second)
        refilled = self._board.drop_and_refill(swapped, DEMO_CLEARED)
        return (CascadeRound(cleared=DEMO_CLEARED, board=refilled),)

    def has_legal_move(self, board: BoardSnapshot) -> bool:
        return board == DEMO_BOARD


def create_demo_game() -> GameController:
    draw_gem = cycle(("G", "Y", "P")).__next__
    board = BoardModel(draw_gem)
    return GameController(lambda: DEMO_BOARD, DemoMatchEngine(board), MoveHistory())
