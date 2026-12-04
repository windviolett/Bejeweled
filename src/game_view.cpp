#include "bejeweled/game_view.hpp"

#include <cstdlib>
#include <exception>
#include <utility>

namespace bejeweled {
namespace {

constexpr wchar_t kWindowClass[] = L"BejeweledGameView";
constexpr int kCellSize = 54;
constexpr int kCellSpacing = kCellSize + 4;
constexpr int kMargin = 20;
constexpr int kGridTop = 45;
constexpr int kClientWidth = 2 * kMargin + kBoardSize * kCellSpacing - 4;
constexpr int kMessageTop = kGridTop + kBoardSize * kCellSpacing + 10;
constexpr int kClientHeight = kMessageTop + 80;
constexpr DWORD kWindowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

COLORREF gem_color(Gem gem) {
    switch (gem) {
        case Gem::red: return RGB(173, 50, 53);
        case Gem::green: return RGB(23, 108, 84);
        case Gem::yellow: return RGB(127, 86, 0);
        case Gem::purple: return RGB(105, 65, 165);
        case Gem::blue: return RGB(34, 90, 182);
    }
    return GetSysColor(COLOR_WINDOWTEXT);
}

Cell cell_from_control(int control) {
    const int offset = control - kFirstCellControl;
    return {offset / kBoardSize, offset % kBoardSize};
}

bool is_cell_control(int control) {
    return control >= kFirstCellControl &&
           control < kFirstCellControl + kBoardSize * kBoardSize;
}

}  // namespace

GameView::GameView(GameActions& game, std::wstring hint) : game_(game), hint_(std::move(hint)) {}

GameView::~GameView() {
    if (window_) {
        DestroyWindow(window_);
    }
}

HWND GameView::window() const noexcept {
    return window_;
}

bool GameView::create(HINSTANCE instance) {
    WNDCLASSW window_class{};
    window_class.hInstance = instance;
    window_class.lpfnWndProc = window_proc;
    window_class.lpszClassName = kWindowClass;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    if (!RegisterClassW(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    RECT bounds{0, 0, kClientWidth, kClientHeight};
    AdjustWindowRect(&bounds, kWindowStyle, FALSE);
    window_ = CreateWindowExW(
        0, kWindowClass, L"宝石消消乐", kWindowStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr, nullptr, instance, this);
    if (!window_) {
        return false;
    }

    const auto add_control = [&](const wchar_t* type, const wchar_t* text, DWORD style,
                                 int x, int y, int width, int height, int control) {
        const auto child = CreateWindowExW(
            0, type, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height, window_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(control)), instance, nullptr);
        if (child) {
            SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        }
        return child;
    };

    summary_ = add_control(L"STATIC", L"", SS_CENTER, 0, 14, kClientWidth, 24, 0);
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const int control = kFirstCellControl + row * kBoardSize + col;
            buttons_[row][col] = add_control(
                L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, kMargin + col * kCellSpacing,
                kGridTop + row * kCellSpacing, kCellSize, kCellSize, control);
            if (!buttons_[row][col]) {
                return false;
            }
        }
    }

    message_ = add_control(L"STATIC", hint_.c_str(), SS_CENTER, 0, kMessageTop, kClientWidth, 24, 0);
    const auto undo = add_control(
        L"BUTTON", L"撤销", WS_TABSTOP, kClientWidth / 2 - 92, kMessageTop + 28, 86, 28, kUndoControl);
    const auto restart = add_control(
        L"BUTTON", L"新局", WS_TABSTOP, kClientWidth / 2 + 6, kMessageTop + 28, 86, 28, kRestartControl);
    if (!summary_ || !message_ || !undo || !restart) {
        return false;
    }

    render();
    return true;
}

int GameView::run(int show_command) {
    ShowWindow(window_, show_command);
    UpdateWindow(window_);
    MSG message{};
    BOOL status;
    while ((status = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(window_, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return status == -1 ? EXIT_FAILURE : static_cast<int>(message.wParam);
}

LRESULT CALLBACK GameView::window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    auto* view = reinterpret_cast<GameView*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!view) {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    if (message == WM_COMMAND && lparam && HIWORD(wparam) == BN_CLICKED) {
        try {
            if (view->on_button(LOWORD(wparam))) {
                return 0;
            }
        } catch (const std::exception&) {
            SetWindowTextW(view->message_, L"操作失败，请尝试重开本局");
            return 0;
        }
    }
    if (message == WM_DRAWITEM && is_cell_control(static_cast<int>(wparam))) {
        view->draw_cell(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam));
        return TRUE;
    }
    if (message == WM_DESTROY) {
        view->window_ = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool GameView::on_button(int control) {
    if (is_cell_control(control)) {
        on_cell(cell_from_control(control));
    } else if (control == kUndoControl) {
        selected_.reset();
        set_message(game_.undo() ? L"已撤销上一手" : L"暂无可撤销的操作");
    } else if (control == kRestartControl) {
        game_.new_game();
        selected_.reset();
        set_message(hint_);
    } else {
        return false;
    }
    render();
    return true;
}

void GameView::on_cell(Cell cell) {
    if (game_.state().finished) {
        return;
    }
    if (!selected_) {
        selected_ = cell;
        set_message(L"请选择要交换的宝石");
    } else if (*selected_ == cell) {
        selected_.reset();
        set_message(hint_);
    } else {
        const auto first = *selected_;
        selected_.reset();
        const auto rounds = game_.try_swap(first, cell);
        if (rounds.empty()) {
            set_message(L"交换无效，请重新选择");
        } else if (game_.state().finished) {
            set_message(L"本局结束，得分 " + std::to_wstring(game_.state().score));
        } else {
            set_message(L"本次完成 " + std::to_wstring(rounds.size()) + L" 轮消除");
        }
    }
}

void GameView::draw_cell(const DRAWITEMSTRUCT& item) const {
    const auto cell = cell_from_control(static_cast<int>(item.CtlID));
    const auto gem = game_.state().board[cell.row][cell.col];
    const bool selected = selected_ && *selected_ == cell;
    RECT bounds = item.rcItem;
    FillRect(item.hDC, &bounds, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    FrameRect(item.hDC, &bounds, GetSysColorBrush(COLOR_3DSHADOW));
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : gem_color(gem));
    const wchar_t label[]{static_cast<wchar_t>(gem), L'\0'};
    DrawTextW(item.hDC, label, 1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (item.itemState & ODS_FOCUS) {
        InflateRect(&bounds, -3, -3);
        DrawFocusRect(item.hDC, &bounds);
    }
}

void GameView::render() const {
    const auto& state = game_.state();
    const auto summary = L"得分 " + std::to_wstring(state.score) +
                         L"    剩余步数 " + std::to_wstring(state.moves_left);
    SetWindowTextW(summary_, summary.c_str());
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            const auto button = buttons_[row][col];
            const wchar_t label[]{static_cast<wchar_t>(state.board[row][col]), L'\0'};
            SetWindowTextW(button, label);
            EnableWindow(button, !state.finished);
            InvalidateRect(button, nullptr, FALSE);
        }
    }
}

void GameView::set_message(const std::wstring& message) const {
    SetWindowTextW(message_, message.c_str());
}

}  // namespace bejeweled
