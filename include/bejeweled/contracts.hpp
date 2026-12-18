#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace bejeweled {

inline constexpr int kBoardSize = 6;
inline constexpr int kMoveLimit = 20;
inline constexpr int kPointsPerGem = 10;

enum class Gem : char { red = 'R', green = 'G', yellow = 'Y', purple = 'P', blue = 'B' };

struct Cell {
    // 行、列均从 0 开始。
    int row;
    int col;
};

constexpr bool operator==(Cell left, Cell right) noexcept {
    return left.row == right.row && left.col == right.col;
}

using BoardSnapshot = std::array<std::array<Gem, kBoardSize>, kBoardSize>;

struct CascadeRound {
    std::vector<Cell> cleared;  // 本轮去重后的消除坐标。
    BoardSnapshot board;        // 本轮下落和补珠后的棋盘。
};

using CascadeRounds = std::vector<CascadeRound>;

struct TurnSummary {
    std::size_t round_count = 0;
    std::size_t cleared_count = 0;
    int score_delta = 0;
};

// 从一手的级联记录汇总轮数、消除颗数和得分。空记录返回全零。
TurnSummary summarize_turn(const CascadeRounds& rounds);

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

    // 返回交换后的副本。匹配模块判断这一步是否符合游戏规则。
    virtual BoardSnapshot swap(const BoardSnapshot& board, Cell first, Cell second) const = 0;
    // 清除给定格，按列下落和补珠，返回填满的新棋盘。
    virtual BoardSnapshot drop_and_refill(
        const BoardSnapshot& board, const std::vector<Cell>& cleared) = 0;
};

class MatchRules {
public:
    virtual ~MatchRules() = default;

    // 空向量表示拒绝交换。成功时按发生顺序返回每一轮消除。
    virtual CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) = 0;
    // 在稳定棋盘上试算合法走法，保持棋盘与补珠序列。
    virtual bool has_legal_move(const BoardSnapshot& board) const = 0;
};

class UndoHistory {
public:
    virtual ~UndoHistory() = default;

    // 保存状态副本。
    virtual void push(const GameState& state) = 0;
    // 取出最近一条状态。历史为空时返回 std::nullopt。
    virtual std::optional<GameState> pop() = 0;
    virtual void clear() = 0;
};

class GameActions {
public:
    virtual ~GameActions() = default;

    // 返回当前状态。跨操作保留状态时应复制快照。
    virtual const GameState& state() const noexcept = 0;
    // 返回本手的级联记录。空向量表示本手无效。
    virtual CascadeRounds try_swap(Cell first, Cell second) = 0;
    // 恢复最近一手之前的状态，返回是否成功。
    virtual bool undo() = 0;
    virtual void new_game() = 0;
};

}  // namespace bejeweled
