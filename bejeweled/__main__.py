"""Run the graphical demo or exercise the same game without opening a window."""

from argparse import ArgumentParser

from .demo import DEMO_CLEARED, DEMO_SWAP, create_demo_game


def main() -> None:
    parser = ArgumentParser(description="Bejeweled course project demo")
    parser.add_argument("--smoke", action="store_true", help="exercise the slide 5 move without a window")
    args = parser.parse_args()
    game = create_demo_game()

    if args.smoke:
        before = game.state
        rounds = game.try_swap(*DEMO_SWAP)
        after = game.state
        if len(rounds) != 1 or rounds[0].cleared != DEMO_CLEARED:
            raise SystemExit("Demo failed to clear the three expected cells")
        if after.score != 30 or after.moves_left != 19:
            raise SystemExit("Demo failed to update the score and remaining moves")
        if not game.undo() or game.state != before:
            raise SystemExit("Demo failed to restore the initial state")
        print(f"Demo passed: score={after.score}, moves_left={after.moves_left}, undo=ok")
        return

    import tkinter as tk

    from .game_view import GameView

    root = tk.Tk()
    GameView(root, game, hint="固定棋盘演示。交换第 3 行第 3 列和第 4 行第 3 列")
    root.mainloop()


if __name__ == "__main__":
    main()
