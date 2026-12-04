#include <iostream>

#include "bejeweled/demo.hpp"

int main() {
    bejeweled::DemoGame demo;
    auto& game = demo.game();

    const auto initial = game.state();
    const auto rounds = game.try_swap(bejeweled::kDemoFirst, bejeweled::kDemoSecond);
    const auto played = game.state();
    if (rounds.size() != 1 || rounds.front().cleared != bejeweled::kDemoCleared ||
        played.score != 30 || played.moves_left != 19 || !played.finished) {
        std::cerr << "The slide 5 exchange did not produce the expected state.\n";
        return 1;
    }
    if (!game.undo() || !(game.state() == initial)) {
        std::cerr << "Undo did not restore the initial state.\n";
        return 1;
    }

    std::cout << "Demo passed: score=" << played.score << ", moves_left=" << played.moves_left
              << ", undo=ok\n";
}
