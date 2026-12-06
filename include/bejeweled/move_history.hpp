#pragma once

#include <optional>
#include <stack>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class MoveHistory final : public UndoHistory {
public:
    void push(const GameState& state) override;
    std::optional<GameState> pop() override;
    void clear() override;

private:
    std::stack<GameState> states_;
};

}  // namespace bejeweled
