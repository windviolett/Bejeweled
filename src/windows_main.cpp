#include <cstdlib>

#include "bejeweled/demo.hpp"
#include "bejeweled/game_view.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    bejeweled::DemoGame demo;
    bejeweled::GameView view(demo.game(), L"固定棋盘演示。交换第 3 行第 3 列和第 4 行第 3 列");
    if (!view.create(instance)) {
        MessageBoxW(nullptr, L"无法创建游戏窗口", L"宝石消消乐", MB_OK | MB_ICONERROR);
        return EXIT_FAILURE;
    }
    return view.run(show_command);
}
