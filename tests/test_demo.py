import unittest

from bejeweled.demo import DEMO_BOARD, DEMO_CLEARED, DEMO_SWAP, create_demo_game


class DemoTests(unittest.TestCase):
    def test_slide_five_exchange_produces_expected_refilled_board(self):
        game = create_demo_game()

        self.assertEqual(game.state.board, DEMO_BOARD)
        rounds = game.try_swap(*DEMO_SWAP)

        self.assertEqual(len(rounds), 1)
        self.assertEqual(rounds[0].cleared, DEMO_CLEARED)
        self.assertEqual(rounds[0].board[1], tuple("GGYPGY"))
        self.assertEqual(rounds[0].board[2], tuple("YYPRGP"))
        self.assertEqual(game.state.score, 30)

    def test_undo_and_replaying_the_demo_move_reproduces_the_result(self):
        game = create_demo_game()
        first = game.try_swap(*DEMO_SWAP)

        self.assertTrue(game.undo())
        self.assertEqual(game.try_swap(*reversed(DEMO_SWAP)), first)
