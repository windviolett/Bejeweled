#include "bejeweled/move_history.hpp"
#include "test_support.hpp"

using namespace bejeweled;
using bejeweled::test::expect;

int main() {
    const GameState first{test::patterned_board(), 0, kMoveLimit, false};
    const GameState second{test::patterned_board(), 30, kMoveLimit - 1, true};
    MoveHistory history;
    expect(!history.pop(), "Empty history should return no state");

    history.push(first);
    history.push(second);
    const auto latest = history.pop();
    const auto older = history.pop();
    expect(latest && *latest == second, "History should return the most recent state first");
    expect(older && *older == first, "History should then return the older state");
    expect(!history.pop(), "Both consumed states should leave history empty");

    history.push(first);
    history.clear();
    expect(!history.pop(), "Clearing history should discard saved states");
}
