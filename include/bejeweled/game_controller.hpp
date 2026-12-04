#pragma once

#include <functional>

#include "bejeweled/contracts.hpp"
#include "bejeweled/move_history.hpp"

namespace bejeweled {

class GameController final : public GameActions {
public:
    GameController(std::function<BoardSnapshot()> new_board, MatchRules& rules);

    const GameState& state() const noexcept override;
    CascadeRounds try_swap(Cell first, Cell second) override;
    bool undo() override;
    void new_game() override;

private:
    std::function<BoardSnapshot()> new_board_;
    MatchRules& rules_;
    MoveHistory history_;
    GameState state_;
};

}  // namespace bejeweled
