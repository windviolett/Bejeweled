#include "bejeweled/demo.hpp"
#include "bejeweled/game_view.hpp"
#include "test_support.hpp"

using namespace bejeweled;
using bejeweled::test::expect;

namespace {

int control_for(Cell cell) {
    return kFirstCellControl + cell.row * kBoardSize + cell.col;
}

void click(HWND window, int control) {
    const auto button = GetDlgItem(window, control);
    expect(button != nullptr && IsWindowEnabled(button), "Expected an enabled Win32 button");
    SendMessageW(window, WM_COMMAND, MAKEWPARAM(control, BN_CLICKED), reinterpret_cast<LPARAM>(button));
}

}  // namespace

int main() {
    DemoGame demo;
    auto& game = demo.game();
    const auto initial = game.state();
    GameView view(game, L"固定棋盘演示");
    expect(view.create(GetModuleHandleW(nullptr)), "Expected a Win32 window");
    const auto window = view.window();

    for (int index = 0; index < kBoardSize * kBoardSize; ++index) {
        expect(GetDlgItem(window, kFirstCellControl + index) != nullptr, "Expected all 36 board controls");
    }
    click(window, control_for({0, 0}));
    click(window, control_for({0, 1}));
    expect(game.state() == initial, "Invalid button moves should preserve the starting state");

    click(window, control_for(kDemoFirst));
    click(window, control_for(kDemoSecond));
    expect(game.state().score == 30 && game.state().moves_left == 19, "The UI should resolve the demo move");
    expect(!IsWindowEnabled(GetDlgItem(window, kFirstCellControl)), "The board should lock on game over");

    click(window, kUndoControl);
    expect(game.state() == initial, "The undo button should restore the initial state");
    click(window, control_for(kDemoFirst));
    click(window, control_for(kDemoSecond));
    click(window, kRestartControl);
    expect(game.state() == initial && !game.undo(), "The new game button should reset state and history");
}
