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

// 棋盘保持逻辑坐标，绘制和鼠标命中共用居中的等比变换。
struct Viewport {
    float scale;
    float x;
    float y;

    Viewport(int width, int height)
        : scale(std::min(static_cast<float>(width) / GameView::kClientWidth,
                         static_cast<float>(height) / GameView::kClientHeight)),
          x((width - GameView::kClientWidth * scale) / 2.f),
          y((height - GameView::kClientHeight * scale) / 2.f) {}
};

POINT logical_point(HWND hwnd, LPARAM position) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const Viewport v(client.right, client.bottom);
    if (v.scale <= 0) return {-1, -1};
    return {static_cast<LONG>(std::floor((GET_X_LPARAM(position) - v.x) / v.scale)),
            static_cast<LONG>(std::floor((GET_Y_LPARAM(position) - v.y) / v.scale))};
}

// 底部两个自绘按钮的位置（与 paint / handle_click 共用）。
constexpr float kButtonWidth = 208.0f;
constexpr float kButtonHeight = 44.0f;
constexpr float kButtonGap = 16.0f;
constexpr float kUndoButtonX = (GameView::kClientWidth - (2.0f * kButtonWidth + kButtonGap)) * 0.5f;
constexpr float kNewGameButtonX = kUndoButtonX + kButtonWidth + kButtonGap;
constexpr float kButtonY = 609.f;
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
        case ViewGem::red: return Color(255, 55, 97);
        case ViewGem::green: return Color(12, 213, 156);
        case ViewGem::yellow: return Color(255, 185, 30);
        case ViewGem::purple: return Color(174, 91, 255);
        case ViewGem::blue: return Color(32, 152, 255);
        default: return Color(0, 0, 0, 0);
    }
}

// 五颗宝石使用不同剪影。以两倍分辨率预绘切面，逐帧只做缩放和透明度变换。
void sparkle(Graphics& g, float x, float y, float r, Color color) {
    const float d = r * 0.24f;
    PointF points[] = {{x,y-r},{x+d,y-d},{x+r,y},{x+d,y+d},
                       {x,y+r},{x-d,y+d},{x-r,y},{x-d,y-d}};
    SolidBrush brush(color);
    g.FillPolygon(&brush, points, 8);
}

std::unique_ptr<Bitmap> make_jewel(ViewGem gem) {
    const Color base = gem_base(gem);
    const Color white(255, 255, 255);
    const Color dark(16, 8, 54);
    std::vector<PointF> rim;
    switch (gem) {
        case ViewGem::red:
            rim = {{-14,-23},{14,-23},{23,-14},{23,14},{14,23},{-14,23},{-23,14},{-23,-14}};
            break;
        case ViewGem::green:
            rim = {{0,-26},{22,-13},{22,13},{0,26},{-22,13},{-22,-13}};
            break;
        case ViewGem::yellow:
            rim = {{0,-26},{26,0},{0,26},{-26,0}};
            break;
        case ViewGem::purple:
            rim = {{-14,-20},{14,-20},{26,-6},{0,25},{-26,-6}};
            break;
        default:
            for (int i = 0; i < 12; ++i) {
                const float angle = (i - 3) * kPi / 6;
                rim.emplace_back(24 * std::cos(angle), 24 * std::sin(angle));
            }
    }

    auto sprite = std::make_unique<Bitmap>(128, 128, PixelFormat32bppPARGB);
    Graphics g(sprite.get());
    g.Clear(Color(0,0,0,0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(64, 64);
    g.ScaleTransform(2, 2);
    const int count = static_cast<int>(rim.size());
    SolidBrush shadow(Color(145, 2, 5, 26));
    g.TranslateTransform(0, 3);
    g.FillPolygon(&shadow, rim.data(), count);
    g.TranslateTransform(0, -3);
    SolidBrush under(base);
    g.FillPolygon(&under, rim.data(), count);
    std::vector<PointF> crown;
    for (PointF p : rim) crown.emplace_back(p.X * 0.59f, p.Y * 0.59f - 2.0f);
    for (int i = 0; i < count; ++i) {
        const int j = (i + 1) % count;
        const float light = -(rim[i].Y + rim[j].Y + 0.55f * (rim[i].X + rim[j].X)) / 50;
        const Color side = blend(base, light > 0 ? white : dark, std::abs(light) * 0.54f);
        PointF panel[] = {rim[i],rim[j],crown[j],crown[i]};
        SolidBrush facet(side);
        g.FillPolygon(&facet, panel, 4);
        PointF triangle[] = {rim[i],crown[j],crown[i]};
        SolidBrush glint(blend(side, i % 2 ? white : dark, 0.21f));
        g.FillPolygon(&glint, triangle, 3);
    }
    LinearGradientBrush face(PointF(-8,-16), PointF(7,16),
                             blend(base, white, 0.42f), blend(base, dark, 0.19f));
    g.FillPolygon(&face, crown.data(), count);
    Pen border(blend(base, white, 0.38f), 0.85f);
    g.DrawPolygon(&border, rim.data(), count);
    Pen inner(Color(118,255,255,255), 0.8f);
    g.DrawPolygon(&inner, crown.data(), count);
    sparkle(g, -8, -10, 4.2f, Color(236,255,255,255));
    return sprite;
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

    font_title_.reset(new Font(family_, 29.0f, FontStyleBold, UnitPixel));
    font_sub_.reset(new Font(family_, 14.0f, FontStyleRegular, UnitPixel));
    font_label_.reset(new Font(family_, 14.0f, FontStyleRegular, UnitPixel));
    font_value_.reset(new Font(family_, 29.0f, FontStyleBold, UnitPixel));
    font_hint_.reset(new Font(family_, 12.0f, FontStyleRegular, UnitPixel));
    font_button_.reset(new Font(family_, 16.0f, FontStyleBold, UnitPixel));
    font_over_.reset(new Font(family_, 30.0f, FontStyleBold, UnitPixel));
    font_big_.reset(new Font(family_, 48.0f, FontStyleBold, UnitPixel));

    // 预生成字母轮廓：原点居中，随宝石一起缩放。
    const float side = kCell * 0.74f;
    for (int id = 1; id <= 5; ++id) {
        jewels_[id] = make_jewel(static_cast<ViewGem>(id));
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        const RectF box(-side * 0.5f, -side * 0.5f + 1.0f, side, side);
        letter_paths_[static_cast<std::size_t>(id)].AddString(
            gem_letter(static_cast<ViewGem>(id)), 1, family_, FontStyleBold, 21.0f, box, &format);
    }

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
    summary_ = {};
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
    display_ = make_view_board(game_.state().board);
    finish_turn();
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
    message_until_ = 0;
    summary_ = summarize_turn(rounds);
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
    if (width <= 0 || height <= 0) return;
    const GraphicsState original = g.Save();
    const Viewport v(width, height);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);

    draw_background(g, width, height);
    g.TranslateTransform(v.x, v.y);
    g.ScaleTransform(v.scale, v.scale);
    draw_header(g);
    draw_stats(g);
    draw_board_panel(g);
    draw_cells(g);

    // 在窗口分辨率下直接绘制，裁掉尚未落到棋盘内的新宝石。
    {
        GraphicsState st = g.Save();
        GraphicsPath panel_path;
        make_round_rect(panel_path, RectF(44.0f, 156.0f, 432.0f, 432.0f), 20.0f);
        g.SetClip(&panel_path);
        draw_gems(g);
        g.Restore(st);
    }

    draw_selection(g);
    if (show_grid_) draw_grid_debug(g);
    draw_combo(g);
    draw_buttons(g);
    draw_footer(g);
    if (over_) draw_overlay(g, width, height);
    g.Restore(original);
}

void GameView::draw_background(Graphics& g, int width, int height) const {
    const RectF full(0, 0, static_cast<float>(width), static_cast<float>(height));
    LinearGradientBrush bg(full, Color(35, 35, 83), Color(9, 14, 35), LinearGradientModeVertical);
    g.FillRectangle(&bg, full);
    // 星点使用固定坐标，不改变补珠随机序列。
    const Viewport v(width, height);
    for (int i = 1; i <= 85; ++i) {
        const float x = static_cast<float>((i * 173 + i * i * 5) % width);
        const float y = static_cast<float>((i * 277 + 7 * i * i) % height);
        if (std::abs(x - width * 0.5f) < 222 * v.scale && y > v.y + 16 * v.scale) continue;
        sparkle(g, x, y, (i % 3 ? 1.4f : 3.2f) * v.scale, Color(118,164,192,255));
    }
}

void GameView::draw_header(Graphics& g) const {
    const Color gold(255,217,131);
    draw_text(g, L"宝石消消乐", font_title_.get(), RectF(120, 14, 280, 44),
              Color(255,244,218), 1);
    Pen line(Color(142,241,201,134), 1.2f);
    for (float side : {-1.f, 1.f}) {
        g.DrawLine(&line, 260+side*124, 37.f, 260+side*211, 37.f);
        sparkle(g, 260+side*111, 37, 9, gold);
        sparkle(g, 260+side*98, 29, 3, gold);
    }
}

void GameView::draw_stats(Graphics& g) {
    const Color gold(255,216,116);
    const Color ice = moves_shown_ <= 3 ? Color(255,132,121) : Color(131,237,229);
    const Color label(203,210,242);
    const float flash = std::max(0.f, 1.f - static_cast<float>(now_ms_ - score_changed_at_) / 420);
    draw_text(g, L"当前得分", font_label_.get(), RectF(44, 66, 90, 42), label, 0);
    draw_text(g, std::to_wstring(score_shown_), font_value_.get(), RectF(116, 65, 126, 42),
              blend(gold, Color(255,255,255), flash), 2);
    Pen divider(Color(96,166,178,236), 1.f);
    g.DrawLine(&divider, 260, 76, 260, 99);
    draw_text(g, L"剩余步数", font_label_.get(), RectF(278, 66, 100, 42), label, 0);
    draw_text(g, std::to_wstring(moves_shown_), font_value_.get(), RectF(382, 65, 94, 42), ice, 2);

    constexpr float gap = 4;
    constexpr float unit = (432.f + gap) / kMoveLimit;
    for (int i = 0; i < kMoveLimit; ++i) {
        fill_round(g, RectF(44 + unit * i, 112, unit - gap, 5), 2.5f,
                   i < moves_shown_ ? ice : Color(65, 72, 113));
    }
    std::wstring status = hint_;
    Color tint = label;
    if (has_selection_) {
        status = L"选择相邻宝石交换，再点一次取消";
    } else if (phase_ == Phase::Bounce || now_ms_ < message_until_) {
        status = message_;
        tint = Color(255,184,158);
    } else if (input_locked_) {
        status = L"消除中    ·    按空格跳过动画";
    } else if (summary_.round_count > 0) {
        status.clear();
        if (summary_.round_count > 1) {
            status = L"连消 " + std::to_wstring(summary_.round_count) + L" 轮     ·     ";
        }
        status += L"消除 " + std::to_wstring(summary_.cleared_count) + L" 颗     ·     +" +
                  std::to_wstring(summary_.score_delta) + L" 分";
        tint = gold;
    }
    draw_text(g, status, font_sub_.get(), RectF(32,121,456,32), tint, 1);
}

void GameView::draw_board_panel(Graphics& g) const {
    const RectF panel(44,156,432,432);
    fill_round(g, RectF(44,162,432,432), 20, Color(110,2,7,22));
    fill_round(g, panel, 20, Color(11,16,42));
    stroke_round(g, panel, 20, Color(109,125,196), 1.6f);
    stroke_round(g, RectF(48,160,424,424), 17, Color(48,56,103), 1.f);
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
            const Color tint = hovered ? Color(65,78,136)
                                       : ((r+c)%2 ? Color(28,36,72) : Color(34,43,83));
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
    const auto index = static_cast<std::size_t>(gem);
    if (show_grid_) {
        cy += 6.f;
        scale *= 0.82f;
    }
    const float size = 64.f * scale;
    const RectF target(cx - size/2, cy - size/2, size, size);
    ImageAttributes opacity;
    if (alpha < 1.f) {
        ColorMatrix matrix = {};
        for (int i = 0; i < 5; ++i) matrix.m[i][i] = 1.f;
        matrix.m[3][3] = alpha;
        opacity.SetColorMatrix(&matrix);
    }
    g.DrawImage(jewels_[index].get(), target, 0, 0, 128, 128, UnitPixel,
                alpha < 1.f ? &opacity : nullptr);
    if (show_grid_) {
        GraphicsState st = g.Save();
        g.TranslateTransform(cx, cy);
        g.ScaleTransform(scale, scale);
        SolidBrush letter(as_alpha(Color(20, 14, 52), alpha));
        g.FillPath(&letter, &letter_paths_[index]);
        g.Restore(st);
    }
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
                      RectF(static_cast<float>(kBoardX + c * kCell),
                            static_cast<float>(kBoardY + r * kCell) + 1.f, kCell, 16.f),
                      Color(212, 228, 255), 1);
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

    draw(kUndoButtonX, L"撤销上一步", false);
    draw(kNewGameButtonX, L"开始新局", true);
}

void GameView::draw_footer(Graphics& g) const {
    draw_text(g, fast_ ? L"Ctrl+Z 撤销　 R 新局　 F2 坐标　 空格 恢复原速"
                       : L"Ctrl+Z 撤销　 R 新局　 F2 坐标　 空格 加速 / 跳过",
              font_hint_.get(), RectF(0, 660, kClientWidth, 30), Color(166,180,217), 1);
}

void GameView::draw_overlay(Graphics& g, int width, int height) const {
    const auto layout = g.Save();
    g.ResetTransform();
    SolidBrush dim(Color(178, 6, 8, 15));
    g.FillRectangle(&dim, 0, 0, width, height);
    g.Restore(layout);

    const RectF card(56.0f, 190.0f, 408.0f, 300.0f);
    fill_round(g, card, 22.0f, Color(255, 26, 32, 46));
    stroke_round(g, card, 22.0f, Color(255, 48, 58, 80), 1.2f);

    draw_text(g, L"本局结束", font_over_.get(), RectF(card.X, card.Y + 22.0f, card.Width, 40.0f),
              Color(255, 240, 244, 252), 1);
    draw_text(g, L"总分", font_label_.get(), RectF(card.X, card.Y + 76.0f, card.Width, 18.0f),
              Color(255, 122, 134, 153), 1);
    draw_text(g, std::to_wstring(score_shown_), font_big_.get(),
              RectF(card.X, card.Y + 94.0f, card.Width, 58.0f), Color(255, 255, 206, 92), 1);
    draw_text(g, moves_shown_ == 0 ? L"步数已用完    ·    Ctrl+Z 撤销上一步"
                                    : L"没有可交换的宝石    ·    Ctrl+Z 撤销上一步", font_sub_.get(),
              RectF(card.X, card.Y + 176.0f, card.Width, 18.0f),
              Color(190,207,231), 1);

    const RectF button(156.0f, 414.0f, 208.0f, 48.0f);
    LinearGradientBrush fill(button, Color(255, 255, 214, 110), Color(255, 238, 176, 62),
                             LinearGradientModeVertical);
    GraphicsPath path;
    make_round_rect(path, button, 14.0f);
    g.FillPath(&fill, &path);
    draw_text(g, L"重新开始", font_button_.get(), button, Color(255, 34, 26, 8), 1);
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
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lparam)->ptMinTrackSize = {390, 540};
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            self->on_paint();
            return 0;

        case WM_TIMER:
            if (wparam == kTimerId) {
                // 高分屏下避免空闲时反复绘制整个窗口，动画最后一帧也要刷新。
                const bool redraw = self->animation_running() || self->has_selection_ ||
                                    self->now_ms_ < self->message_until_ ||
                                    self->now_ms_ - self->score_changed_at_ < 420;
                self->tick(GetTickCount64());
                if (redraw) self->render();
            }
            return 0;

        case WM_MOUSEMOVE: {
            const POINT p = logical_point(hwnd, lparam);
            Cell cell{};
            const bool hovered = cell_at(p.x, p.y, &cell);
            if (hovered != self->has_hover_ || (hovered && !(cell == self->hover_))) {
                self->has_hover_ = hovered;
                self->hover_ = cell;
                self->render();
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            const POINT p = logical_point(hwnd, lparam);
            self->handle_click(p.x, p.y);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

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

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT frame{};
    if (!AdjustWindowRectEx(&frame, style, FALSE, 0)) return false;
    const int borderX = frame.right - frame.left;
    const int borderY = frame.bottom - frame.top;
    RECT work{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) return false;
    const int availableX = work.right - work.left;
    const int availableY = work.bottom - work.top;
    HDC screen = GetDC(nullptr);
    const int dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen) ReleaseDC(nullptr, screen);
    const float desired = std::max(1.25f, dpi / 96.f);
    const Viewport fit(availableX - borderX - 16, availableY - borderY - 16);
    const float scale = std::min(desired, fit.scale);
    const int width = static_cast<int>(kClientWidth * scale) + borderX;
    const int height = static_cast<int>(kClientHeight * scale) + borderY;
    window_ = CreateWindowExW(0, L"BejeweledGameView", L"宝石消消乐", style,
                              work.left + (availableX - width) / 2,
                              work.top + (availableY - height) / 2, width, height, nullptr,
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
