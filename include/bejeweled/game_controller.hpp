#pragma once

#include <functional>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class GameController final : public GameActions {
public:
    // 启动入口接线后先调用 new_game()，再交给界面。两个引用应比控制器活得更久。
    GameController(std::function<BoardSnapshot()> new_board, MatchRules& rules, UndoHistory& history);

    const GameState& state() const noexcept override;
    CascadeRounds try_swap(Cell first, Cell second) override;
    bool undo() override;
    // 连续 100 个候选盘均无合法走法时抛出 std::runtime_error，原局和撤销历史不变。
    void new_game() override;

private:
    std::function<BoardSnapshot()> new_board_;
    MatchRules& rules_;
    UndoHistory& history_;
    GameState state_;
};

}  // namespace bejeweled
