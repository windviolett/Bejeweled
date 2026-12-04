#include "bejeweled/demo.hpp"
#include "test_support.hpp"

using namespace bejeweled;
using bejeweled::test::expect;

int main() {
    DemoGame demo;
    auto& game = demo.game();
    expect(game.state().board == kDemoBoard, "The original board should match slide 5");
    expect(game.try_swap({0, 0}, {0, 1}).empty(), "Other moves should be rejected in the demo");

    const auto rounds = game.try_swap(kDemoFirst, kDemoSecond);
    expect(rounds.size() == 1 && rounds[0].cleared == kDemoCleared, "Exactly three expected cells should clear");
    const auto played = game.state();
    constexpr std::array next_row{Gem::green, Gem::green, Gem::yellow, Gem::purple, Gem::green, Gem::yellow};
    constexpr std::array cleared_row{Gem::yellow, Gem::yellow, Gem::purple, Gem::red, Gem::green, Gem::purple};
    expect(played.board[1] == next_row && played.board[2] == cleared_row, "Gravity should produce the fixed rows");
    expect(played.score == 30, "The demo should score 30 points");

    expect(game.undo(), "The demo should support undo");
    game.try_swap(kDemoSecond, kDemoFirst);
    expect(game.state() == played, "Reversing the selected endpoints should replay the same demo result");
}
