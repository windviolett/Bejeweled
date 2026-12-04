#pragma once

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class MatchEngine final : public MatchRules {
public:
    explicit MatchEngine(BoardOperations& board);

    CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) override;
    bool has_legal_move(const BoardSnapshot& board) const override;

private:
    BoardOperations& board_;
};

}  // namespace bejeweled
