"""Tkinter interface driven by a GameActions implementation."""

import tkinter as tk
from functools import partial

from .contracts import Cell, GameActions

BACKGROUND = "#EDF1F5"
TEXT = "#172D40"
SELECTED = "#FFDEA0"
GEM_COLORS = {"R": "#AD3235", "G": "#176C54", "Y": "#7F5600", "P": "#6941A5", "B": "#225AB6"}


class GameView:
    def __init__(self, root: tk.Tk, game: GameActions, hint: str = "选择相邻的两颗宝石") -> None:
        self._game = game
        self._hint = hint
        self._selected: Cell | None = None
        self._summary = tk.StringVar(root)
        self._message = tk.StringVar(root, value=hint)

        root.title("宝石消消乐")
        root.configure(bg=BACKGROUND)
        panel = tk.Frame(root, bg=BACKGROUND, padx=24, pady=20)
        panel.pack()
        tk.Label(panel, textvariable=self._summary, bg=BACKGROUND, fg=TEXT).pack(pady=(0, 12))

        board = tk.Frame(panel, bg=BACKGROUND)
        board.pack()
        self._buttons: dict[Cell, tk.Button] = {}
        for row, gems in enumerate(game.state.board):
            for col, _ in enumerate(gems):
                cell = (row, col)
                button = tk.Button(
                    board, width=4, height=2, font=("Segoe UI", 13, "bold"),
                    command=partial(self._select, cell),
                )
                button.grid(row=row, column=col, padx=2, pady=2)
                self._buttons[cell] = button

        tk.Label(panel, textvariable=self._message, bg=BACKGROUND, fg=TEXT).pack(pady=12)
        actions = tk.Frame(panel, bg=BACKGROUND)
        actions.pack()
        tk.Button(actions, text="撤销", width=8, command=self._undo).pack(side="left", padx=4)
        tk.Button(actions, text="新局", width=8, command=self._restart).pack(side="left", padx=4)
        self._render()

    def _render(self) -> None:
        state = self._game.state
        self._summary.set(f"得分 {state.score}    剩余步数 {state.moves_left}")
        for (row, col), button in self._buttons.items():
            gem = state.board[row][col]
            color = GEM_COLORS.get(gem, TEXT)
            button.configure(
                text=gem, fg=color, disabledforeground=color,
                bg=SELECTED if self._selected == (row, col) else "white",
                state="disabled" if state.finished else "normal",
            )

    def _select(self, cell: Cell) -> None:
        if self._selected is None:
            self._selected = cell
            self._message.set("请选择要交换的宝石")
        elif self._selected == cell:
            self._selected = None
            self._message.set(self._hint)
        else:
            rounds = self._game.try_swap(self._selected, cell)
            self._selected = None
            if self._game.state.finished:
                self._message.set(f"本局结束，得分 {self._game.state.score}")
            elif rounds:
                self._message.set(f"本次完成 {len(rounds)} 轮消除")
            else:
                self._message.set("交换无效，请重新选择")
        self._render()

    def _undo(self) -> None:
        self._selected = None
        self._message.set("已撤销上一手" if self._game.undo() else "暂无可撤销的操作")
        self._render()

    def _restart(self) -> None:
        self._game.new_game()
        self._selected = None
        self._message.set(self._hint)
        self._render()
