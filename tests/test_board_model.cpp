#include <stdexcept>

#include "bejeweled/board_model.hpp"
#include "test_support.hpp"

using namespace bejeweled;
using bejeweled::test::expect;
using bejeweled::test::patterned_board;

void check_swapping_and_bounds() {
    BoardModel model([] { return Gem::green; });
    const auto board = patterned_board();
    auto expected = board;
    expected[0][0] = Gem::green;
    expected[0][1] = Gem::red;

    expect(model.swap(board, {0, 0}, {0, 1}) == expected, "Swap should exchange two gems");
    expect(board == patterned_board(), "Swap should preserve the input snapshot");

    const std::array<Cell, 4> outside{{{-1, 0}, {kBoardSize, 0}, {0, -1}, {0, kBoardSize}}};
    for (const auto cell : outside) {
        bool rejected = false;
        try {
            model.swap(board, {0, 0}, cell);
        } catch (const std::out_of_range&) {
            rejected = true;
        }
        expect(rejected, "Out-of-bounds coordinates should be rejected");
    }
}

void check_dropping_and_refilling() {
    const auto board = patterned_board();
    constexpr std::array refills{Gem::green, Gem::yellow, Gem::purple};
    std::size_t draws = 0;
    BoardModel model([&] { return refills.at(draws++); });

    // Remove two cells from column 0 and one from column 1, with a repeated cell.
    const auto result = model.drop_and_refill(board, {{0, 0}, {4, 0}, {2, 1}, {2, 1}});
    const std::array column_zero{Gem::green, Gem::yellow, Gem::green, Gem::yellow, Gem::purple, Gem::red};
    const std::array column_one{Gem::purple, Gem::green, Gem::yellow, Gem::blue, Gem::red, Gem::green};
    for (int row = 0; row < kBoardSize; ++row) {
        expect(result[row][0] == column_zero[row], "Column 0 should preserve survivor order");
        expect(result[row][1] == column_one[row], "Column 1 should consume the next refill");
        for (int col = 2; col < kBoardSize; ++col) {
            expect(result[row][col] == board[row][col], "Unaffected columns should remain intact");
        }
    }
    expect(draws == refills.size(), "Each removed cell should consume one refill");
}

int main() {
    check_swapping_and_bounds();
    check_dropping_and_refilling();
}
