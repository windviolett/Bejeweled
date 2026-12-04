import unittest

from bejeweled.contracts import MOVE_LIMIT, CascadeRound
from bejeweled.game_controller import GameController
from bejeweled.move_history import MoveHistory

BOARD = (("R", "G", "R"), ("B", "R", "B"), ("G", "B", "G"))
NEXT_BOARD = (("Y", "Y", "Y"), ("B", "G", "B"), ("G", "B", "G"))
FINAL_BOARD = (("P", "R", "Y"), ("B", "G", "B"), ("G", "B", "G"))
SWAP = ((0, 1), (1, 1))
ROUNDS = (
    CascadeRound(((0, 0), (0, 1), (0, 2)), NEXT_BOARD),
    CascadeRound(((0, 0), (0, 1), (0, 2)), FINAL_BOARD),
)


class FixedRules:
    def resolve_swap(self, board, first, second):
        return ROUNDS if (first, second) == SWAP else ()

    def has_legal_move(self, board):
        return board == BOARD


class GameControllerTests(unittest.TestCase):
    def setUp(self):
        self.game = GameController(lambda: BOARD, FixedRules(), MoveHistory())
        self.initial = self.game.state

    def test_invalid_swap_preserves_state_and_history(self):
        self.assertEqual(self.game.try_swap((0, 0), (2, 2)), ())
        self.assertEqual(self.game.state, self.initial)
        self.assertFalse(self.game.undo())

    def test_cascade_scores_both_rounds_and_costs_one_move(self):
        self.assertEqual(self.game.try_swap(*SWAP), ROUNDS)
        self.assertEqual(self.game.state.board, FINAL_BOARD)
        self.assertEqual(self.game.state.score, 60)
        self.assertEqual(self.game.state.moves_left, MOVE_LIMIT - 1)
        self.assertTrue(self.game.state.finished)
        self.assertEqual(self.game.try_swap(*SWAP), ())

    def test_reaching_move_limit_ends_game_even_with_a_legal_move(self):
        class AlwaysPlayableRules(FixedRules):
            def has_legal_move(self, board):
                return True

        game = GameController(lambda: BOARD, AlwaysPlayableRules(), MoveHistory())
        for _ in range(MOVE_LIMIT):
            self.assertEqual(game.try_swap(*SWAP), ROUNDS)

        self.assertTrue(game.state.finished)
        self.assertEqual(game.state.moves_left, 0)
        self.assertEqual(game.try_swap(*SWAP), ())

    def test_undo_restores_board_score_moves_and_game_status(self):
        self.game.try_swap(*SWAP)

        self.assertTrue(self.game.undo())
        self.assertEqual(self.game.state, self.initial)
        self.assertFalse(self.game.undo())

    def test_restart_clears_previous_history(self):
        self.game.try_swap(*SWAP)
        self.game.new_game()

        self.assertEqual(self.game.state, self.initial)
        self.assertFalse(self.game.undo())
