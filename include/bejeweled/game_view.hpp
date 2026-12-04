#pragma once

#include <optional>
#include <string>
#include <windows.h>

#include "bejeweled/contracts.hpp"

namespace bejeweled {

inline constexpr int kFirstCellControl = 100;
inline constexpr int kUndoControl = 200;
inline constexpr int kRestartControl = 201;

class GameView {
public:
    GameView(GameActions& game, std::wstring hint);
    ~GameView();
    GameView(const GameView&) = delete;
    GameView& operator=(const GameView&) = delete;

    bool create(HINSTANCE instance);
    int run(int show_command);
    HWND window() const noexcept;

private:
    static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

    bool on_button(int control);
    void on_cell(Cell cell);
    void draw_cell(const DRAWITEMSTRUCT& item) const;
    void render() const;
    void set_message(const std::wstring& message) const;

    GameActions& game_;
    std::wstring hint_;
    std::optional<Cell> selected_;
    HWND window_ = nullptr;
    HWND summary_ = nullptr;
    HWND message_ = nullptr;
    std::array<std::array<HWND, kBoardSize>, kBoardSize> buttons_{};
};

}  // namespace bejeweled
