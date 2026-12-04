#pragma once

#include <optional>
#include <stack>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

class MoveHistory {
public:
    void push(const GameState& state);
    std::optional<GameState> pop();
    void clear();

private:
    std::stack<GameState> states_;
};

}  // namespace bejeweled
