import unittest

from bejeweled.contracts import GameState
from bejeweled.move_history import MoveHistory


class MoveHistoryTests(unittest.TestCase):
    def test_history_pops_most_recent_state_first(self):
        first = GameState((("R",),))
        second = GameState((("G",),), score=30, moves_left=19)
        history = MoveHistory()
        history.push(first)
        history.push(second)

        self.assertEqual(history.pop(), second)
        self.assertEqual(history.pop(), first)
        self.assertIsNone(history.pop())

    def test_clear_discards_snapshots(self):
        history = MoveHistory()
        history.push(GameState((("R",),)))

        history.clear()

        self.assertIsNone(history.pop())
