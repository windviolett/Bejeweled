import unittest

from bejeweled.board_model import BoardModel


class BoardModelTests(unittest.TestCase):
    def test_swap_leaves_original_snapshot_intact(self):
        board = (("R", "G"), ("B", "Y"))
        model = BoardModel(lambda: "P")

        swapped = model.swap(board, (0, 1), (1, 1))

        self.assertEqual(swapped, (("R", "Y"), ("B", "G")))
        self.assertEqual(board, (("R", "G"), ("B", "Y")))

    def test_drop_preserves_survivor_order_and_uses_fixed_refills(self):
        board = (("R", "Y"), ("G", "P"), ("B", "R"))
        gems = iter(("Y", "P", "G"))
        model = BoardModel(gems.__next__)

        refilled = model.drop_and_refill(board, ((0, 0), (2, 0), (1, 1)))

        self.assertEqual(refilled, (("Y", "G"), ("P", "Y"), ("G", "R")))

    def test_cells_outside_the_board_are_rejected(self):
        board = (("R", "G"), ("B", "Y"))
        model = BoardModel(lambda: "P")

        for cell in ((-1, 0), (2, 0), (0, -1), (0, 2)):
            with self.subTest(cell=cell), self.assertRaises(IndexError):
                model.swap(board, (0, 0), cell)
