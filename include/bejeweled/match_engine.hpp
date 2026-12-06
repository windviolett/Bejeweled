#pragma once

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class MatchEngine final : public MatchRules {
public:
    explicit MatchEngine(BoardOperations& board);

    CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) override;
    bool has_legal_move(const BoardSnapshot& board) const override;

private:
    // 扫描棋盘上的所有横竖三连，返回去重后的坐标。
    static std::vector<Cell> find_matches(const BoardSnapshot& board);

    BoardOperations& board_;
};

}  // namespace bejeweled
