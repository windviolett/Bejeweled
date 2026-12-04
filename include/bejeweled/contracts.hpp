#pragma once

#include <array>
#include <vector>

namespace bejeweled {

inline constexpr int kBoardSize = 6;
inline constexpr int kMoveLimit = 20;
inline constexpr int kPointsPerGem = 10;

enum class Gem : char { red = 'R', green = 'G', yellow = 'Y', purple = 'P', blue = 'B' };

struct Cell {
    int row;
    int col;
};

constexpr bool operator==(Cell left, Cell right) noexcept {
    return left.row == right.row && left.col == right.col;
}

using BoardSnapshot = std::array<std::array<Gem, kBoardSize>, kBoardSize>;

struct CascadeRound {
    std::vector<Cell> cleared;
    BoardSnapshot board;
};

using CascadeRounds = std::vector<CascadeRound>;

struct GameState {
    BoardSnapshot board{};
    int score = 0;
    int moves_left = kMoveLimit;
    bool finished = false;
};

inline bool operator==(const GameState& left, const GameState& right) {
    return left.board == right.board && left.score == right.score &&
           left.moves_left == right.moves_left && left.finished == right.finished;
}

class BoardOperations {
public:
    virtual ~BoardOperations() = default;

    virtual BoardSnapshot swap(const BoardSnapshot& board, Cell first, Cell second) const = 0;
    virtual BoardSnapshot drop_and_refill(
        const BoardSnapshot& board, const std::vector<Cell>& cleared) = 0;
};

class MatchRules {
public:
    virtual ~MatchRules() = default;

    // An empty result rejects the swap. Each round contains unique cleared cells.
    virtual CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) = 0;
    virtual bool has_legal_move(const BoardSnapshot& board) const = 0;
};

class GameActions {
public:
    virtual ~GameActions() = default;

    virtual const GameState& state() const noexcept = 0;
    virtual CascadeRounds try_swap(Cell first, Cell second) = 0;
    virtual bool undo() = 0;
    virtual void new_game() = 0;
};

}  // namespace bejeweled
