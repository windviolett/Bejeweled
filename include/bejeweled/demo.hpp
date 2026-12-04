#pragma once

#include <cstddef>

#include "bejeweled/board_model.hpp"
#include "bejeweled/game_controller.hpp"

namespace bejeweled {

extern const BoardSnapshot kDemoBoard;
extern const std::vector<Cell> kDemoCleared;
inline constexpr Cell kDemoFirst{2, 2};
inline constexpr Cell kDemoSecond{3, 2};

class DemoGame {
public:
    DemoGame();
    DemoGame(const DemoGame&) = delete;
    DemoGame& operator=(const DemoGame&) = delete;

    GameActions& game() noexcept;

private:
    class DemoRules final : public MatchRules {
    public:
        explicit DemoRules(BoardOperations& board) : board_(board) {}

        CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) override;
        bool has_legal_move(const BoardSnapshot& board) const override;

    private:
        BoardOperations& board_;
    };

    std::size_t refill_index_ = 0;
    BoardModel board_;
    DemoRules rules_;
    GameController game_;
};

}  // namespace bejeweled
