#include "bejeweled/game_view.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <gdiplus.h>
#include <windowsx.h>

using namespace Gdiplus;

namespace bejeweled {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr int kLayerPad = 12;  // 宝石图层的四周留白，容纳投影与缩放

// 底部两个自绘按钮的位置（与 paint / handle_click 共用）。
constexpr float kButtonWidth = 112.0f;
constexpr float kButtonHeight = 34.0f;
constexpr float kButtonGap = 16.0f;
constexpr float kUndoButtonX = (GameView::kClientWidth - (2.0f * kButtonWidth + kButtonGap)) * 0.5f;
constexpr float kNewGameButtonX = kUndoButtonX + kButtonWidth + kButtonGap;
constexpr float kButtonY = 596.0f;
constexpr float kOverlayButtonX = 156.0f;
constexpr float kOverlayButtonY = 414.0f;
constexpr float kOverlayButtonW = 208.0f;
constexpr float kOverlayButtonH = 48.0f;
constexpr UINT_PTR kTimerId = 1;
constexpr int kControlUndo = 1;
constexpr int kControlNewGame = 2;

// 命中测试用的格子校验；真正的交换合法性仍由 MatchEngine 判断。
bool in_bounds(Cell cell) {
    return cell.row >= 0 && cell.row < kBoardSize && cell.col >= 0 && cell.col < kBoardSize;
}

bool is_adjacent(Cell first, Cell second) {
    if (!in_bounds(first) || !in_bounds(second)) return false;
    const int dr = first.row - second.row;
    const int dc = first.col - second.col;
    return (dr == 0 && (dc == 1 || dc == -1)) || (dc == 0 && (dr == 1 || dr == -1));
}

Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto mix = [t](int x, int y) { return static_cast<BYTE>(std::lround(x + (y - x) * t)); };
    return Color(a.GetA(), mix(a.GetR(), b.GetR()), mix(a.GetG(), b.GetG()),
                 mix(a.GetB(), b.GetB()));
}

Color as_alpha(Color c, float m) {
    const int a = static_cast<int>(std::lround(c.GetA() * std::clamp(m, 0.0f, 1.0f)));
    return Color(static_cast<BYTE>(std::clamp(a, 0, 255)), c.GetR(), c.GetG(), c.GetB());
}

// GDI+ 的 GraphicsPath 拷贝构造是私有的，统一用输出参数构造。
void make_round_rect(GraphicsPath& path, RectF r, float radius) {
    const float d = std::min({radius * 2.0f, r.Width, r.Height});
    if (d <= 0.5f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void fill_round(Graphics& g, RectF r, float radius, Color c) {
    GraphicsPath path;
    make_round_rect(path, r, radius);
    SolidBrush brush(c);
    g.FillPath(&brush, &path);
}

void stroke_round(Graphics& g, RectF r, float radius, Color c, float width) {
    GraphicsPath path;
    make_round_rect(path, r, radius);
    Pen pen(c, width);
    g.DrawPath(&pen, &path);
}

Color gem_base(ViewGem gem) {
    switch (gem) {
        case ViewGem::red: return Color(255, 233, 84, 96);
        case ViewGem::green: return Color(255, 72, 196, 138);
        case ViewGem::yellow: return Color(255, 243, 190, 72);
        case ViewGem::purple: return Color(255, 156, 126, 226);
        case ViewGem::blue: return Color(255, 70, 138, 236);
        default: return Color(0, 0, 0, 0);
    }
}

const wchar_t* gem_letter(ViewGem gem) {
    switch (gem) {
        case ViewGem::red: return L"R";
        case ViewGem::green: return L"G";
        case ViewGem::yellow: return L"Y";
        case ViewGem::purple: return L"P";
        case ViewGem::blue: return L"B";
        default: return L"";
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// 显示层棋盘与契约棋盘互转
// ---------------------------------------------------------------------------
ViewBoard make_view_board(const BoardSnapshot& board) {
    ViewBoard view{};
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            switch (board[r][c]) {
                case Gem::red: view[r][c] = ViewGem::red; break;
                case Gem::green: view[r][c] = ViewGem::green; break;
                case Gem::yellow: view[r][c] = ViewGem::yellow; break;
                case Gem::purple: view[r][c] = ViewGem::purple; break;
                case Gem::blue: view[r][c] = ViewGem::blue; break;
                default: view[r][c] = ViewGem::empty; break;
            }
        }
    }
    return view;
}

// ---------------------------------------------------------------------------
// 纯函数：下落轨迹推导
// ---------------------------------------------------------------------------
std::vector<GemMotion> plan_fall(const ViewBoard& withHoles, const ViewBoard& after) {
    std::vector<GemMotion> out;
    for (int c = 0; c < kBoardSize; ++c) {
        // 自下而上收集幸存者：drop_and_refill 保证列内相对顺序不变，
        // 所以第 i 个幸存者最终落在倒数第 i 行。
        std::vector<int> survivors;
        for (int r = kBoardSize - 1; r >= 0; --r) {
            if (withHoles[r][c] != ViewGem::empty) survivors.push_back(r);
        }
        const int holes = kBoardSize - static_cast<int>(survivors.size());
        if (holes == 0) continue;  // 该列没有空洞，不产生任何轨迹
        for (std::size_t i = 0; i < survivors.size(); ++i) {
            const int from = survivors[i];
            const int to = kBoardSize - 1 - static_cast<int>(i);
            out.push_back({withHoles[from][c], c, static_cast<double>(from),
                           static_cast<double>(to)});
        }
        // 新珠从棋盘正上方依次落入最上面 holes 格。
        for (int r = 0; r < holes; ++r) {
            out.push_back({after[r][c], c, static_cast<double>(r - holes),
                           static_cast<double>(r)});
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// 构造 / 布局
// ---------------------------------------------------------------------------
GameView::GdiplusSession::GdiplusSession() {
    GdiplusStartupInput input;
    ok = GdiplusStartup(&token, &input, nullptr) == Ok;
}

GameView::GdiplusSession::~GdiplusSession() {
    if (ok) GdiplusShutdown(token);
}

GameView::GameView(GameActions& game, std::wstring hint)
    : game_(game), hint_(std::move(hint)) {
    if (!gdiplus_.ok) throw std::runtime_error("GDI+ startup failed");
    SetProcessDPIAware();

    auto* owned = new FontFamily(L"Microsoft YaHei UI");
    if (owned->GetLastStatus() == Ok) {
        family_owner_.reset(owned);
        family_ = family_owner_.get();
    } else {
        delete owned;
        family_ = FontFamily::GenericSansSerif();
    }

    font_title_.reset(new Font(family_, 26.0f, FontStyleBold, UnitPixel));
    font_sub_.reset(new Font(family_, 12.0f, FontStyleRegular, UnitPixel));
    font_label_.reset(new Font(family_, 12.0f, FontStyleRegular, UnitPixel));
    font_value_.reset(new Font(family_, 26.0f, FontStyleBold, UnitPixel));
    font_hint_.reset(new Font(family_, 11.0f, FontStyleRegular, UnitPixel));
    font_button_.reset(new Font(family_, 13.0f, FontStyleBold, UnitPixel));
    font_over_.reset(new Font(family_, 30.0f, FontStyleBold, UnitPixel));
    font_big_.reset(new Font(family_, 48.0f, FontStyleBold, UnitPixel));

    // 预生成字母轮廓：原点居中，随宝石一起缩放。
    const float side = kCell * 0.74f;
    for (int id = 1; id <= 5; ++id) {
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        const RectF box(-side * 0.5f, -side * 0.5f + 1.0f, side, side);
        letter_paths_[static_cast<std::size_t>(id)].AddString(
            gem_letter(static_cast<ViewGem>(id)), 1, family_, FontStyleBold, 21.0f, box, &format);
    }

    gem_layer_.reset(new Bitmap(kColsPx + kLayerPad * 2, kRowsPx + kLayerPad * 2,
                                PixelFormat32bppPARGB));

    reset_view();
}

GameView::~GameView() {
    if (window_ != nullptr && IsWindow(window_)) {
        KillTimer(window_, kTimerId);
        DestroyWindow(window_);
    }
    window_ = nullptr;
}

bool GameView::cell_at(int px, int py, Cell* out) {
    if (px < kBoardX || py < kBoardY) return false;
    if (px >= kBoardX + kColsPx || py >= kBoardY + kRowsPx) return false;
    if (out != nullptr) {
        out->col = (px - kBoardX) / kCell;
        out->row = (py - kBoardY) / kCell;
    }
    return true;
}

float GameView::cell_cx(int col) {
    return static_cast<float>(kBoardX + col * kCell) + kCell * 0.5f;
}

float GameView::cell_cy(double row) {
    return static_cast<float>(kBoardY) + static_cast<float>(row) * kCell + kCell * 0.5f;
}

// ---------------------------------------------------------------------------
// 状态
// ---------------------------------------------------------------------------
void GameView::reset_view() {
    display_ = make_view_board(game_.state().board);
    rounds_.clear();
    round_index_ = 0;
    cleared_.clear();
    fall_motions_.clear();
    fall_column_.assign(kBoardSize, false);
    has_selection_ = false;
    has_hover_ = false;
    phase_ = Phase::Idle;
    input_locked_ = false;
    message_.clear();
    message_until_ = 0;
    over_ = game_.state().finished;
    refresh_stats();
}

void GameView::refresh_stats() {
    const GameState& s = game_.state();
    if (s.score != score_shown_) score_changed_at_ = now_ms_;
    score_shown_ = s.score;
    moves_shown_ = s.moves_left;
}

float GameView::progress() const {
    if (phase_ == Phase::Idle || phase_length_ == 0) return 1.0f;
    const double p = static_cast<double>(now_ms_ - phase_start_) /
                     static_cast<double>(phase_length_);
    return static_cast<float>(std::clamp(p, 0.0, 1.0));
}

float GameView::ease_out(float t) const {
    const float inv = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - inv * inv * inv;
}

// ---------------------------------------------------------------------------
// 交互
// ---------------------------------------------------------------------------
void GameView::handle_click(int px, int py) {
    if (over_) {
        const RectF button(kOverlayButtonX, kOverlayButtonY, kOverlayButtonW, kOverlayButtonH);
        if (button.Contains(static_cast<REAL>(px), static_cast<REAL>(py))) {
            on_button(kControlNewGame);
        }
        return;
    }
    if (input_locked_ || phase_ != Phase::Idle) return;

    const RectF undo_button(kUndoButtonX, kButtonY, kButtonWidth, kButtonHeight);
    if (undo_button.Contains(static_cast<REAL>(px), static_cast<REAL>(py))) {
        on_button(kControlUndo);
        return;
    }
    const RectF new_game_button(kNewGameButtonX, kButtonY, kButtonWidth, kButtonHeight);
    if (new_game_button.Contains(static_cast<REAL>(px), static_cast<REAL>(py))) {
        on_button(kControlNewGame);
        return;
    }

    Cell cell{};
    if (!cell_at(px, py, &cell)) {
        has_selection_ = false;
        render();
        return;
    }
    on_cell(cell);
}

void GameView::on_cell(Cell cell) {
    if (over_ || input_locked_ || phase_ != Phase::Idle) return;
    if (!has_selection_) {
        has_selection_ = true;
        selected_ = cell;
        render();
        return;
    }
    if (cell == selected_) {
        has_selection_ = false;
        render();
        return;
    }
    if (is_adjacent(selected_, cell)) {
        const Cell first = selected_;
        has_selection_ = false;
        commit_swap(first, cell);
    } else {
        selected_ = cell;
        render();
    }
}

bool GameView::on_button(int control) {
    // 动画播放期间，撤销、新局等会改变游戏状态的操作一律暂停。
    if (input_locked_ || phase_ != Phase::Idle) return control == kControlUndo ||
                                                    control == kControlNewGame;
    if (control == kControlUndo) {
        has_selection_ = false;
        if (game_.undo()) {
            reset_view();
        } else {
            set_message(L"没有可撤销的操作。");
        }
        render();
        return true;
    }
    if (control == kControlNewGame) {
        try {
            game_.new_game();
            reset_view();
        } catch (const std::exception&) {
            set_message(L"新局生成失败，请再试一次。");
            MessageBoxW(window_, L"新局生成失败，请再试一次。", L"宝石消消乐",
                        MB_OK | MB_ICONWARNING);
        }
        render();
        return true;
    }
    return false;
}

void GameView::handle_key(unsigned vk, bool ctrl) {
    switch (vk) {
        case VK_ESCAPE:
            has_selection_ = false;
            break;
        case 'Z':
            if (ctrl) on_button(kControlUndo);
            break;
        case 'R':
            on_button(kControlNewGame);
            break;
        case VK_F2:
            show_grid_ = !show_grid_;
            break;
        case VK_SPACE:
            skip_animation();
            break;
        default:
            break;
    }
    render();
}

void GameView::skip_animation() {
    if (phase_ == Phase::Idle) {
        fast_ = !fast_;
        return;
    }
    // 直接把显示层拉到模型终态。
    display_ = make_view_board(game_.state().board);
    phase_ = Phase::Idle;
    rounds_.clear();
    round_index_ = 0;
    cleared_.clear();
    fall_motions_.clear();
    input_locked_ = false;
    refresh_stats();
    over_ = game_.state().finished;
    render();
}

// ---------------------------------------------------------------------------
// 动画流程
// ---------------------------------------------------------------------------
void GameView::commit_swap(Cell a, Cell b) {
    has_selection_ = false;
    swap_a_ = a;
    swap_b_ = b;

    // 控制器会就地改写状态，动画必须先按值复制旧棋盘。
    const BoardSnapshot before = game_.state().board;
    swap_before_ = make_view_board(before);
    display_ = swap_before_;

    CascadeRounds rounds = game_.try_swap(a, b);

    if (rounds.empty()) {
        input_locked_ = true;
        phase_ = Phase::Bounce;  // 非法交换：抖一下，模型本就未变
        phase_start_ = now_ms_;
        phase_length_ = fast_ ? 60 : 200;
        set_message(L"这两颗宝石交换后不能消除，请重新选择。");
        render();
        return;
    }

    BoardSnapshot swapped = before;
    std::swap(swapped[a.row][a.col], swapped[b.row][b.col]);
    start_cascade_animation(std::move(swapped), std::move(rounds));
}

void GameView::start_cascade_animation(BoardSnapshot swapped_board, CascadeRounds rounds) {
    swap_result_ = make_view_board(swapped_board);
    rounds_.clear();
    rounds_.reserve(rounds.size());
    for (const CascadeRound& round : rounds) {
        ViewRound view_round;
        view_round.cleared = round.cleared;
        view_round.board = make_view_board(round.board);
        rounds_.push_back(std::move(view_round));
    }
    round_index_ = 0;
    phase_ = Phase::Swap;
    phase_start_ = now_ms_;
    phase_length_ = fast_ ? 30 : 130;
    input_locked_ = true;
    render();
}

void GameView::start_round(std::size_t index) {
    round_from_ = display_;
    round_to_ = rounds_[index].board;
    cleared_ = rounds_[index].cleared;
    phase_ = Phase::Clear;
    phase_start_ = now_ms_;
    phase_length_ = fast_ ? 40 : 170;
}

void GameView::advance_animation() {
    switch (phase_) {
        case Phase::Swap:
            display_ = swap_result_;
            start_round(0);
            break;

        case Phase::Bounce:
            phase_ = Phase::Idle;
            input_locked_ = false;
            break;

        case Phase::Clear: {
            fall_from_ = round_from_;
            for (const Cell& cell : cleared_) fall_from_[cell.row][cell.col] = ViewGem::empty;
            fall_motions_ = plan_fall(fall_from_, round_to_);
            fall_column_.assign(kBoardSize, false);
            for (const GemMotion& m : fall_motions_) fall_column_[m.col] = true;
            phase_ = Phase::Fall;
            phase_start_ = now_ms_;
            phase_length_ = fast_ ? 60 : 240;
            break;
        }

        case Phase::Fall:
            display_ = round_to_;
            ++round_index_;
            if (round_index_ < rounds_.size()) {
                start_round(round_index_);
            } else {
                finish_turn();
            }
            break;

        case Phase::Idle:
            break;
    }
}

void GameView::finish_turn() {
    phase_ = Phase::Idle;
    rounds_.clear();
    round_index_ = 0;
    cleared_.clear();
    fall_motions_.clear();
    input_locked_ = false;
    refresh_stats();
    over_ = game_.state().finished;
}

void GameView::render() {
    if (window_ != nullptr && IsWindow(window_)) {
        InvalidateRect(window_, nullptr, FALSE);
    }
}

void GameView::set_message(const std::wstring& message) {
    message_ = message;
    message_until_ = now_ms_ + 1600;
}

void GameView::tick(std::uint64_t now_ms) {
    now_ms_ = now_ms;
    if (phase_ == Phase::Idle) return;
    if (now_ms - phase_start_ < phase_length_) return;
    advance_animation();
}

// ---------------------------------------------------------------------------
// 绘制
// ---------------------------------------------------------------------------
void GameView::draw_text(Graphics& g, const std::wstring& text, const Font* font,
                         RectF box, Color color, int align) {
    StringFormat format;
    format.SetAlignment(align == 0   ? StringAlignmentNear
                        : align == 1 ? StringAlignmentCenter
                                     : StringAlignmentFar);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush brush(color);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), font, box, &format, &brush);
}

void GameView::paint(Graphics& g, int width, int height) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);

    draw_background(g, width, height);
    draw_header(g);
    draw_stats(g);
    draw_board_panel(g);
    draw_cells(g);

    {
        Graphics layer(gem_layer_.get());
        layer.SetSmoothingMode(SmoothingModeAntiAlias);
        layer.SetPixelOffsetMode(PixelOffsetModeHalf);
        layer.Clear(Color(0, 0, 0, 0));
        layer.TranslateTransform(-static_cast<REAL>(kBoardX - kLayerPad),
                                 -static_cast<REAL>(kBoardY - kLayerPad));
        draw_gems(layer);
    }
    {
        GraphicsState st = g.Save();
        GraphicsPath panel_path;
        make_round_rect(panel_path, RectF(44.0f, 156.0f, 432.0f, 432.0f), 20.0f);
        g.SetClip(&panel_path);
        g.DrawImage(gem_layer_.get(), kBoardX - kLayerPad, kBoardY - kLayerPad);
        g.Restore(st);
    }

    draw_selection(g);
    if (show_grid_) draw_grid_debug(g);
    draw_combo(g);
    draw_buttons(g);
    draw_footer(g);
    if (over_) draw_overlay(g, width, height);
}

void GameView::draw_background(Graphics& g, int width, int height) const {
    const RectF full(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    LinearGradientBrush bg(full, Color(255, 20, 24, 37), Color(255, 9, 11, 18),
                           LinearGradientModeVertical);
    g.FillRectangle(&bg, full);

    GraphicsPath glow;
    glow.AddEllipse(width * 0.5f - 280.0f, -220.0f, 560.0f, 400.0f);
    PathGradientBrush soft(&glow);
    soft.SetCenterColor(Color(48, 74, 122, 255));
    Color surround[1] = {Color(0, 74, 122, 255)};
    int count = 1;
    soft.SetSurroundColors(surround, &count);
    g.FillPath(&soft, &glow);
}

void GameView::draw_header(Graphics& g) const {
    draw_text(g, L"宝石消消乐", font_title_.get(), RectF(28.0f, 18.0f, 300.0f, 36.0f),
              Color(255, 240, 244, 252), 0);
    draw_text(g, L"数据结构综合实训 · 专题 06 · 6×6 五色三消", font_sub_.get(),
              RectF(28.0f, 54.0f, 460.0f, 18.0f), Color(255, 122, 134, 153), 0);

    // 右上角标识
    const RectF badge(420.0f, 22.0f, 72.0f, 24.0f);
    fill_round(g, badge, 12.0f, Color(255, 28, 34, 50));
    stroke_round(g, badge, 12.0f, Color(255, 43, 51, 70), 1.0f);
    draw_text(g, L"GameView", font_hint_.get(), badge, Color(255, 128, 140, 160), 1);
}

void GameView::draw_stats(Graphics& g) {
    const bool score_flash = (now_ms_ - score_changed_at_) < 420;
    const float flash = score_flash ? (1.0f - static_cast<float>(now_ms_ - score_changed_at_) / 420.0f)
                                    : 0.0f;
    const Color score_color = blend(Color(255, 240, 244, 252), Color(255, 255, 206, 92), flash);

    const RectF card_score(28.0f, 88.0f, 222.0f, 62.0f);
    const RectF card_moves(270.0f, 88.0f, 222.0f, 62.0f);

    auto card = [&](const RectF& r) {
        fill_round(g, r, 14.0f, Color(255, 24, 29, 43));
        stroke_round(g, r, 14.0f, Color(255, 36, 43, 61), 1.0f);
    };
    card(card_score);
    card(card_moves);

    draw_text(g, L"分数", font_label_.get(), RectF(44.0f, 96.0f, 120.0f, 16.0f),
              Color(255, 122, 134, 153), 0);
    draw_text(g, std::to_wstring(score_shown_), font_value_.get(),
              RectF(44.0f, 112.0f, 190.0f, 34.0f), score_color, 0);

    draw_text(g, L"剩余步数", font_label_.get(), RectF(286.0f, 96.0f, 120.0f, 16.0f),
              Color(255, 122, 134, 153), 0);
    const Color moves_color = moves_shown_ <= 3 ? Color(255, 244, 126, 120)
                                                : Color(255, 240, 244, 252);
    draw_text(g, std::to_wstring(moves_shown_), font_value_.get(),
              RectF(286.0f, 112.0f, 190.0f, 34.0f), moves_color, 0);
}

void GameView::draw_board_panel(Graphics& g) const {
    const RectF panel(44.0f, 156.0f, 432.0f, 432.0f);
    fill_round(g, panel, 20.0f, Color(255, 19, 24, 36));
    stroke_round(g, panel, 20.0f, Color(255, 34, 41, 58), 1.2f);
}

void GameView::draw_cells(Graphics& g) const {
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            const RectF cell(static_cast<float>(kBoardX + c * kCell) + 5.0f,
                             static_cast<float>(kBoardY + r * kCell) + 5.0f,
                             static_cast<float>(kCell) - 10.0f,
                             static_cast<float>(kCell) - 10.0f);
            const bool hovered = has_hover_ && hover_.row == r && hover_.col == c &&
                                 !input_locked_ && phase_ == Phase::Idle && !over_;
            const Color tint = hovered ? Color(255, 33, 40, 56) : Color(255, 26, 31, 46);
            fill_round(g, cell, 13.0f, tint);
        }
    }
}

void GameView::draw_gems(Graphics& g) {
    switch (phase_) {
        case Phase::Idle: {
            for (int r = 0; r < kBoardSize; ++r)
                for (int c = 0; c < kBoardSize; ++c)
                    draw_gem(g, cell_cx(c), cell_cy(r), display_[r][c], 1.0f, 1.0f);
            break;
        }

        case Phase::Swap: {
            const float t = ease_out(progress());
            const Cell a = swap_a_;
            const Cell b = swap_b_;
            for (int r = 0; r < kBoardSize; ++r) {
                for (int c = 0; c < kBoardSize; ++c) {
                    if ((r == a.row && c == a.col) || (r == b.row && c == b.col)) continue;
                    draw_gem(g, cell_cx(c), cell_cy(r), display_[r][c], 1.0f, 1.0f);
                }
            }
            const float ax = cell_cx(a.col) + (cell_cx(b.col) - cell_cx(a.col)) * t;
            const float ay = cell_cy(a.row) + (cell_cy(b.row) - cell_cy(a.row)) * t;
            const float bx = cell_cx(b.col) + (cell_cx(a.col) - cell_cx(b.col)) * t;
            const float by = cell_cy(b.row) + (cell_cy(a.row) - cell_cy(b.row)) * t;
            draw_gem(g, ax, ay, display_[a.row][a.col], 1.0f, 1.0f);
            draw_gem(g, bx, by, display_[b.row][b.col], 1.0f, 1.0f);
            break;
        }

        case Phase::Bounce: {
            // 非法交换：两颗宝石朝对方轻轻一顶再弹回，模型本就未变。
            const float t = progress();
            const float k = std::sin(kPi * t) * 0.20f;
            const Cell a = swap_a_;
            const Cell b = swap_b_;
            const float dx = static_cast<float>(b.col - a.col) * kCell * k;
            const float dy = static_cast<float>(b.row - a.row) * kCell * k;
            for (int r = 0; r < kBoardSize; ++r) {
                for (int c = 0; c < kBoardSize; ++c) {
                    if ((r == a.row && c == a.col) || (r == b.row && c == b.col)) continue;
                    draw_gem(g, cell_cx(c), cell_cy(r), display_[r][c], 1.0f, 1.0f);
                }
            }
            draw_gem(g, cell_cx(a.col) + dx, cell_cy(a.row) + dy, display_[a.row][a.col],
                     1.0f, 1.0f);
            draw_gem(g, cell_cx(b.col) - dx, cell_cy(b.row) - dy, display_[b.row][b.col],
                     1.0f, 1.0f);
            break;
        }

        case Phase::Clear: {
            const float t = progress();
            const float alpha = 1.0f - t * t;
            const float scale = 1.0f - 0.55f * t;
            for (int r = 0; r < kBoardSize; ++r) {
                for (int c = 0; c < kBoardSize; ++c) {
                    const bool hit = std::any_of(
                        cleared_.begin(), cleared_.end(),
                        [r, c](const Cell& cell) { return cell.row == r && cell.col == c; });
                    if (hit) {
                        draw_gem(g, cell_cx(c), cell_cy(r), display_[r][c], alpha, scale);
                    } else {
                        draw_gem(g, cell_cx(c), cell_cy(r), display_[r][c], 1.0f, 1.0f);
                    }
                }
            }
            // 消除格的高亮扩散环
            for (const Cell& cell : cleared_) {
                const float radius = (0.30f + 0.26f * t) * kCell;
                const float cx = cell_cx(cell.col);
                const float cy = cell_cy(cell.row);
                Pen ring(Color(static_cast<BYTE>((1.0f - t) * 190.0f), 255, 255, 255), 2.0f);
                g.DrawEllipse(&ring, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
            }
            break;
        }

        case Phase::Fall: {
            const float t = progress();
            const float eased = t * t;  // 重力：先慢后快
            for (const GemMotion& m : fall_motions_) {
                const double row = m.rowFrom + (m.rowTo - m.rowFrom) * eased;
                draw_gem(g, cell_cx(m.col), cell_cy(row), m.gem, 1.0f, 1.0f);
            }
            for (int r = 0; r < kBoardSize; ++r) {
                for (int c = 0; c < kBoardSize; ++c) {
                    if (fall_column_[c]) continue;
                    draw_gem(g, cell_cx(c), cell_cy(r), round_to_[r][c], 1.0f, 1.0f);
                }
            }
            break;
        }
    }
}

void GameView::draw_gem(Graphics& g, float cx, float cy, ViewGem gem, float alpha,
                        float scale) const {
    if (gem == ViewGem::empty || alpha <= 0.02f || scale <= 0.02f) return;

    const Color base = gem_base(gem);
    const float side = kCell * 0.74f;

    GraphicsState st = g.Save();
    g.TranslateTransform(cx, cy);
    g.ScaleTransform(scale, scale);

    const RectF body(-side * 0.5f, -side * 0.5f, side, side);
    const float radius = side * 0.30f;

    RectF shadow = body;
    shadow.Y += 3.0f;
    fill_round(g, shadow, radius, Color(static_cast<BYTE>(alpha * 70.0f), 0, 0, 0));

    GraphicsPath path;
    make_round_rect(path, body, radius);
    LinearGradientBrush paint(
        body, as_alpha(blend(base, Color(255, 255, 255, 255), 0.42f), alpha),
        as_alpha(blend(base, Color(255, 0, 0, 0), 0.32f), alpha), LinearGradientModeVertical);
    g.FillPath(&paint, &path);

    // 顶部光泽：裁剪在宝石轮廓内的渐隐亮带，别盖住字母。
    {
        GraphicsState sheen_state = g.Save();
        g.SetClip(&path);
        const RectF sheen_rect(-side * 0.5f, -side * 0.5f, side, side * 0.58f);
        LinearGradientBrush sheen(
            sheen_rect, Color(static_cast<BYTE>(alpha * 92.0f), 255, 255, 255),
            Color(0, 255, 255, 255), LinearGradientModeVertical);
        g.FillRectangle(&sheen, sheen_rect);
        g.Restore(sheen_state);
    }

    Pen edge(as_alpha(blend(base, Color(255, 0, 0, 0), 0.50f), alpha), 1.6f);
    g.DrawPath(&edge, &path);

    SolidBrush letter_brush(Color(static_cast<BYTE>(alpha * 118.0f), 255, 255, 255));
    const auto index = static_cast<std::size_t>(static_cast<int>(gem));
    g.FillPath(&letter_brush, &letter_paths_[index]);

    g.Restore(st);
}

void GameView::draw_selection(Graphics& g) const {
    if (!has_selection_ || over_) return;
    const Cell c = selected_;
    const RectF inner(static_cast<float>(kBoardX + c.col * kCell) + 5.0f,
                      static_cast<float>(kBoardY + c.row * kCell) + 5.0f,
                      static_cast<float>(kCell) - 10.0f,
                      static_cast<float>(kCell) - 10.0f);
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(now_ms_) * 0.0055f);

    const RectF halo(inner.X - 4.0f, inner.Y - 4.0f, inner.Width + 8.0f, inner.Height + 8.0f);
    stroke_round(g, halo, 17.0f,
                 Color(static_cast<BYTE>(45.0f + 55.0f * pulse), 255, 208, 92), 5.0f);
    stroke_round(g, inner, 13.0f, Color(255, 255, 214, 110), 2.4f);
}

void GameView::draw_combo(Graphics& g) const {
    // 只有发生级联（>=2 轮）时才提示；第 N 轮显示“连击 ×N”。
    if (rounds_.size() < 2) return;
    if (phase_ != Phase::Clear && phase_ != Phase::Fall) return;

    const float t = progress();
    const float alpha = std::min(1.0f, 2.2f * (1.0f - t));
    if (alpha <= 0.02f) return;

    const std::wstring text = L"连击 ×" + std::to_wstring(round_index_ + 1);
    const float cx = kClientWidth * 0.5f;
    const float cy = static_cast<float>(kBoardY) + kRowsPx * 0.5f;
    const RectF plate(cx - 96.0f, cy - 30.0f, 192.0f, 60.0f);

    fill_round(g, plate, 16.0f, Color(static_cast<BYTE>(alpha * 150.0f), 8, 10, 18));
    stroke_round(g, plate, 16.0f, Color(static_cast<BYTE>(alpha * 210.0f), 255, 206, 92), 2.0f);
    draw_text(g, text, font_over_.get(), plate,
              Color(static_cast<BYTE>(alpha * 255.0f), 255, 214, 110), 1);
}

void GameView::draw_grid_debug(Graphics& g) const {
    Pen line(Color(90, 120, 200, 255), 1.0f);
    for (int c = 0; c <= kBoardSize; ++c) {
        const float x = static_cast<float>(kBoardX + c * kCell);
        g.DrawLine(&line, x, static_cast<float>(kBoardY), x,
                   static_cast<float>(kBoardY + kRowsPx));
    }
    for (int r = 0; r <= kBoardSize; ++r) {
        const float y = static_cast<float>(kBoardY + r * kCell);
        g.DrawLine(&line, static_cast<float>(kBoardX), y, static_cast<float>(kBoardX + kColsPx),
                   y);
    }
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            draw_text(g, L"(" + std::to_wstring(r) + L"," + std::to_wstring(c) + L")",
                      font_hint_.get(),
                      RectF(static_cast<float>(kBoardX + c * kCell) + 4.0f,
                            static_cast<float>(kBoardY + r * kCell) + 3.0f, 60.0f, 12.0f),
                      Color(190, 150, 200, 255), 0);
        }
    }
}

void GameView::draw_buttons(Graphics& g) const {
    const bool enabled = phase_ == Phase::Idle && !input_locked_ && !over_;

    auto draw = [&](float x, const wchar_t* label, bool primary) {
        const RectF button(x, kButtonY, kButtonWidth, kButtonHeight);
        if (primary) {
            LinearGradientBrush fill(
                button, enabled ? Color(255, 255, 214, 110) : Color(255, 142, 132, 96),
                enabled ? Color(255, 238, 176, 62) : Color(255, 108, 100, 72),
                LinearGradientModeVertical);
            GraphicsPath path;
            make_round_rect(path, button, 12.0f);
            g.FillPath(&fill, &path);
            draw_text(g, label, font_button_.get(), button,
                      enabled ? Color(255, 34, 26, 8) : Color(170, 70, 62, 42), 1);
        } else {
            fill_round(g, button, 12.0f, Color(255, 24, 29, 43));
            stroke_round(g, button, 12.0f,
                         enabled ? Color(255, 58, 68, 92) : Color(255, 40, 46, 62), 1.0f);
            draw_text(g, label, font_button_.get(), button,
                      enabled ? Color(255, 240, 244, 252) : Color(120, 150, 160, 178), 1);
        }
    };

    draw(kUndoButtonX, L"撤销", false);
    draw(kNewGameButtonX, L"新局", true);
}

void GameView::draw_footer(Graphics& g) const {
    std::wstring line1;
    if (input_locked_) {
        line1 = L"动画播放中 · 棋盘输入已锁定";
    } else if (now_ms_ < message_until_) {
        line1 = message_;
    } else if (!hint_.empty()) {
        line1 = hint_;
    } else {
        line1 = L"点击两颗相邻宝石交换 · 再点一次取消";
    }
    draw_text(g, line1, font_sub_.get(),
              RectF(0.0f, 640.0f, static_cast<float>(kClientWidth), 18.0f),
              Color(255, 112, 124, 144), 1);
    draw_text(g, L"Ctrl+Z 撤销　R 新局　F2 网格　空格 加速/跳过", font_hint_.get(),
              RectF(0.0f, 662.0f, static_cast<float>(kClientWidth), 18.0f),
              Color(255, 82, 92, 110), 1);
}

void GameView::draw_overlay(Graphics& g, int width, int height) const {
    SolidBrush dim(Color(178, 6, 8, 15));
    g.FillRectangle(&dim, 0, 0, width, height);

    const RectF card(56.0f, 190.0f, 408.0f, 300.0f);
    fill_round(g, card, 22.0f, Color(255, 26, 32, 46));
    stroke_round(g, card, 22.0f, Color(255, 48, 58, 80), 1.2f);

    draw_text(g, L"本局结束", font_over_.get(), RectF(card.X, card.Y + 22.0f, card.Width, 40.0f),
              Color(255, 240, 244, 252), 1);
    draw_text(g, L"总分", font_label_.get(), RectF(card.X, card.Y + 76.0f, card.Width, 18.0f),
              Color(255, 122, 134, 153), 1);
    draw_text(g, std::to_wstring(score_shown_), font_big_.get(),
              RectF(card.X, card.Y + 94.0f, card.Width, 58.0f), Color(255, 255, 206, 92), 1);
    draw_text(g, L"点击下方按钮开始新的一局", font_hint_.get(),
              RectF(card.X, card.Y + 176.0f, card.Width, 18.0f),
              Color(255, 110, 122, 142), 1);

    const RectF button(156.0f, 414.0f, 208.0f, 48.0f);
    LinearGradientBrush fill(button, Color(255, 255, 214, 110), Color(255, 238, 176, 62),
                             LinearGradientModeVertical);
    GraphicsPath path;
    make_round_rect(path, button, 14.0f);
    g.FillPath(&fill, &path);
    draw_text(g, L"重新开始", font_value_.get(), button, Color(255, 34, 26, 8), 1);
}

// ---------------------------------------------------------------------------
// 窗口
// ---------------------------------------------------------------------------
LRESULT CALLBACK GameView::window_proc(HWND hwnd, UINT message, WPARAM wparam,
                                       LPARAM lparam) {
    GameView* self = reinterpret_cast<GameView*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    if (message == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = static_cast<GameView*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->window_ = hwnd;
    }
    if (self == nullptr) return DefWindowProcW(hwnd, message, wparam, lparam);

    switch (message) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            self->on_paint();
            return 0;

        case WM_TIMER:
            if (wparam == kTimerId) {
                self->tick(GetTickCount64());
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_MOUSEMOVE:
            if (Cell cell{}; cell_at(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam), &cell)) {
                self->hover_ = cell;
                self->has_hover_ = true;
            } else {
                self->has_hover_ = false;
            }
            return 0;

        case WM_LBUTTONDOWN:
            self->handle_click(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_KEYDOWN:
            self->handle_key(static_cast<unsigned>(wparam),
                             GetKeyState(VK_CONTROL) < 0);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

void GameView::on_paint() {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(window_, &ps);
    RECT rc{};
    GetClientRect(window_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width > 0 && height > 0) {
        Bitmap buffer(width, height, PixelFormat32bppPARGB);
        {
            Graphics g(&buffer);
            paint(g, width, height);
        }
        Graphics target(dc);
        target.DrawImage(&buffer, 0, 0, width, height);
    }
    EndPaint(window_, &ps);
}

bool GameView::create(HINSTANCE instance) {
    if (window_ != nullptr) return true;

    instance_ = instance != nullptr ? instance : GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = &GameView::window_proc;
    wc.hInstance = instance_;
    // 用 MAKEINTRESOURCEW 而不是 IDC_ARROW：后者随 UNICODE 宏变成 A 版指针，
    // 与 LoadCursorW 的形参类型不匹配，会让不带 -DUNICODE 的构建直接编译失败。
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.lpszClassName = L"BejeweledGameView";
    RegisterClassExW(&wc);

    RECT rc{0, 0, kClientWidth, kClientHeight};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    window_ = CreateWindowExW(0, L"BejeweledGameView", L"宝石消消乐", style, CW_USEDEFAULT,
                              CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr,
                              nullptr, instance_, this);
    if (window_ == nullptr) return false;
    reset_view();
    return true;
}

int GameView::run(int show_command) {
    if (window_ == nullptr) return 1;

    ShowWindow(window_, show_command);
    UpdateWindow(window_);
    SetTimer(window_, kTimerId, 16, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (IsWindow(window_)) KillTimer(window_, kTimerId);
    return static_cast<int>(msg.wParam);
}

HWND GameView::window() const noexcept {
    return window_;
}

bool save_png(Bitmap& bitmap, const std::wstring& path) {
    CLSID encoder{};
    UINT count = 0;
    UINT size = 0;
    GetImageEncodersSize(&count, &size);
    if (size == 0) return false;
    std::vector<BYTE> buffer(size);
    auto* info = reinterpret_cast<ImageCodecInfo*>(buffer.data());
    GetImageEncoders(count, size, info);
    bool found = false;
    for (UINT i = 0; i < count; ++i) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            encoder = info[i].Clsid;
            found = true;
            break;
        }
    }
    if (!found) return false;
    return bitmap.Save(path.c_str(), &encoder, nullptr) == Ok;
}

void GameView::capture_shot(const std::wstring& path, int width, int height) {
    Bitmap bitmap(width, height, PixelFormat32bppPARGB);
    {
        Graphics g(&bitmap);
        paint(g, width, height);
    }
    save_png(bitmap, path);
}

}  // namespace bejeweled
