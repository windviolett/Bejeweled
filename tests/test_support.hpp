#pragma once

#include <cstdlib>
#include <iostream>
#include <string_view>

#include "bejeweled/contracts.hpp"

namespace bejeweled::test {

inline void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

inline BoardSnapshot patterned_board() {
    constexpr std::array gems{Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::blue};
    BoardSnapshot board{};
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            board[row][col] = gems[(row + col) % gems.size()];
        }
    }
    return board;
}

}  // namespace bejeweled::test
