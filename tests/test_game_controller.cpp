#include "bejeweled/game_controller.hpp"
#include "test_support.hpp"

using namespace bejeweled;
using bejeweled::test::expect;
using bejeweled::test::patterned_board;

namespace {

constexpr Cell kFirst{0, 1};
constexpr Cell kSecond{1, 1};

class FixedRules final : public MatchRules {
public:
    explicit FixedRules(bool always_playable = false) : always_playable_(always_playable) {}

    CascadeRounds resolve_swap(const BoardSnapshot& board, Cell first, Cell second) override {
        if (!(first == kFirst && second == kSecond)) {
            return {};
        }
        auto round_one = board;
        round_one[0][0] = Gem::yellow;
        auto round_two = round_one;
        round_two[0][0] = Gem::purple;
        const std::vector<Cell> cleared{{0, 0}, {0, 1}, {0, 2}};
        return {{cleared, round_one}, {cleared, round_two}};
    }

    bool has_legal_move(const BoardSnapshot& board) const override {
        return always_playable_ || board == patterned_board();
    }

private:
    bool always_playable_;
};

void check_cascade_accounting_and_history() {
    FixedRules rules;
    GameController game(patterned_board, rules);
    const auto initial = game.state();

    expect(game.try_swap({0, 0}, {2, 2}).empty(), "Invalid swaps should be rejected");
    expect(game.state() == initial && !game.undo(), "Invalid swaps should preserve state and history");

    const auto rounds = game.try_swap(kFirst, kSecond);
    expect(rounds.size() == 2, "Both cascade rounds should reach the caller");
    expect(game.state().board == rounds.back().board, "Controller should keep the final board");
    expect(game.state().score == 60, "Both cascade rounds should score");
    expect(game.state().moves_left == kMoveLimit - 1, "A cascade should cost one move");
    expect(game.state().finished, "The game should end when no legal move remains");
    expect(game.try_swap(kFirst, kSecond).empty(), "A finished game should reject input");

    expect(game.undo() && game.state() == initial, "Undo should restore the complete state");
    expect(!game.undo(), "Undo should consume one history entry");

    game.try_swap(kFirst, kSecond);
    game.new_game();
    expect(game.state() == initial && !game.undo(), "Restart should reset state and history");
}

void check_move_limit() {
    FixedRules rules(true);
    GameController game(patterned_board, rules);

    for (int step = 0; step < kMoveLimit; ++step) {
        expect(game.try_swap(kFirst, kSecond).size() == 2, "A legal move should be accepted");
    }
    expect(game.state().finished && game.state().moves_left == 0, "Zero moves should end the game");
    expect(game.try_swap(kFirst, kSecond).empty(), "A move should be refused at the move limit");
}

}  // namespace

int main() {
    check_cascade_accounting_and_history();
    check_move_limit();
}
