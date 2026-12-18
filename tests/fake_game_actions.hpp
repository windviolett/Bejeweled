// FakeGameActions —— D 岗自测用的 GameActions 替身。
//
// 依据 team-work.md："独立验收用返回固定状态和逐轮快照的 GameActions 替身，
// 检查点选反馈、连续级联、输入锁定和结算显示。" 本文件不属于 GameView 模块，
// 只是让 D 在 A/B/C 尚未联调时也能独立开发、演示和回归。
//
// 这里的内联三消逻辑只为让演示能真正玩起来，不是 MatchEngine 的正式实现。
#pragma once

#include <cstdint>
#include <stack>
#include <vector>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class FakeGameActions final : public GameActions {
public:
    static constexpr int kStartMoves = kMoveLimit;
    static constexpr int kScorePerGem = kPointsPerGem;

    FakeGameActions();

    // ---- GameActions ----
    const GameState& state() const noexcept override { return state_; }
    CascadeRounds try_swap(Cell first, Cell second) override;
    bool undo() override;
    void new_game() override;

    // ---- 仅供演示脚本与自测，不属于 GameActions 接口 ----
    bool find_legal_move(Cell* first, Cell* second) const;
    void set_moves_left(int moves) { state_.moves_left = moves; }
    // 载入固定棋盘与固定补珠序列，用于可复现的验收演示。
    void load_board(const BoardSnapshot& board, std::vector<Gem> refill = {});
    const std::vector<Gem>& refill_sequence() const { return refill_; }

private:
    std::vector<Cell> find_matches(const BoardSnapshot& board) const;
    void drop_and_refill(BoardSnapshot& board, const std::vector<Cell>& cleared);

    void generate_board();
    Gem next_refill();
    CascadeRounds resolve(BoardSnapshot& board);

    GameState state_{};
    std::stack<GameState> history_{};
    std::vector<Gem> refill_{};  // 固定补珠序列；用尽后走伪随机
    std::size_t refill_pos_{};
    std::uint32_t rng_{0x5EED1234u};
};

}  // namespace bejeweled
