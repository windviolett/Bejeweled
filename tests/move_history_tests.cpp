#include "bejeweled/move_history.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace bejeweled;
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::logic_error(message);
    }
}

// 构造用于测试的游戏状态。
GameState make_state(int score, int moves,
                     Gem gem, bool finished = false) {
    GameState state{};

    for (auto& row : state.board) {
        row.fill(gem);
    }

    state.score = score;
    state.moves_left = moves;
    state.finished = finished;

    return state;
}

// 空栈测试
void test_empty() {
    MoveHistory history;

    check(!history.pop().has_value(),
          "Empty stack must return nullopt");
}
//完整状态保存与恢复
void test_round_trip() {
    MoveHistory history;

    const auto state = make_state(
        100, 0, Gem::red, true);

    history.push(state);

    check(history.pop() == state,
          "Snapshot must restore all fields");

    check(!history.pop(),
          "Pop must remove snapshot");
}

// 后进先出测试
void test_lifo() {
    MoveHistory history;

    const auto a = make_state(0, 20, Gem::red);
    const auto b = make_state(30, 19, Gem::green);
    const auto c = make_state(60, 18, Gem::blue);

    history.push(a);
    history.push(b);
    history.push(c);

    check(history.pop() == c, "Expected C");
    check(history.pop() == b, "Expected B");
    check(history.pop() == a, "Expected A");
    check(!history.pop(), "Stack must be empty");
}

// 快照独立性测试
void test_copy() {
    MoveHistory history;

    auto state = make_state(30, 19, Gem::red);
    const auto original = state;

    history.push(state);

    state.board[0][0] = Gem::blue;
    state.score = 999;
    state.moves_left = 0;
    state.finished = true;

    check(history.pop() == original,
          "Snapshot must be independent");
}

// 清空历史测试
void test_clear() {
    MoveHistory history;

    history.push(make_state(0, 20, Gem::red));
    history.push(make_state(30, 19, Gem::green));

    history.clear();

    check(!history.pop(),
          "Clear must remove all snapshots");

    history.clear();

    check(!history.pop(),
          "Clearing empty stack must be safe");
}

// 清空后重新使用
void test_reuse() {
    MoveHistory history;

    history.push(make_state(30, 19, Gem::red));
    history.clear();

    const auto fresh = make_state(0, 20, Gem::blue);
    history.push(fresh);

    check(history.pop() == fresh,
          "New snapshot must be available");

    check(!history.pop(),
          "Old snapshots must not return");
}

}  

int main() {
    try {
        test_empty();
        test_round_trip();
        test_lifo();
        test_copy();
        test_clear();
        test_reuse();

        std::cout << "All 6 MoveHistory tests passed.\n";
        return 0;

    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}