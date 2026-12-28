// GameView —— D 岗交付模块：棋盘绘制、选中与高亮、分数步数显示、
// 按轮次播放消除与下落、结算界面、动画期间输入锁定。
//
// 分层铁律：
//   1. 不判断能否消除、不算分、不判交换合法性 —— 全部通过 GameActions 向控制器要结果；
//   2. 不改模型棋盘 —— 只维护自己的一份显示副本 display_；
//   3. 永不阻塞 —— 动画全靠 tick() 推进，不用 sleep。
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bejeweled/contracts.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

namespace bejeweled {

// 视图层内部的宝石表示：在契约的五种颜色之外增加 empty，仅用于动画中间态。
enum class ViewGem : int { empty = 0, red, green, yellow, purple, blue };

// 显示层棋盘，允许消除和下落动画期间出现空格；契约里的 BoardSnapshot 始终填满。
using ViewBoard = std::array<std::array<ViewGem, kBoardSize>, kBoardSize>;

// 契约棋盘（始终填满）→ 显示层棋盘。
ViewBoard make_view_board(const BoardSnapshot& board);

// 一颗宝石的下落轨迹（纯数据结构，便于单测）。
struct GemMotion {
    ViewGem gem{ViewGem::empty};
    int col{};
    double rowFrom{};
    double rowTo{};
};

// 纯函数：由「消除后留空的棋盘」和「补珠后的棋盘」推导出全部下落轨迹。
//
// 依赖 BoardOperations::drop_and_refill 的约定 —— 列内剩余宝石保持相对顺序，
// 因此幸存者按自下而上的次序依次落到最下面若干行，新珠从顶部上方落入。
std::vector<GemMotion> plan_fall(const ViewBoard& withHoles, const ViewBoard& after);

class GameView {
public:
    GameView(GameActions& game, std::wstring hint);
    ~GameView();

    GameView(const GameView&) = delete;
    GameView& operator=(const GameView&) = delete;

    // ---- 窗口生命周期（C 的启动入口调用）----
    bool create(HINSTANCE instance);
    int run(int show_command);
    HWND window() const noexcept;

    // ---- 布局常量（渲染、命中测试、单测共用一处定义）----
    static constexpr int kCell = 68;
    static constexpr int kRowsPx = kCell * kBoardSize;  // 408
    static constexpr int kColsPx = kCell * kBoardSize;  // 408
    static constexpr int kBoardX = 56;
    static constexpr int kBoardY = 168;
    static constexpr int kClientWidth = 520;
    static constexpr int kClientHeight = 700;

    // ---- 渲染：窗口双缓冲与离线截图共用同一个 paint ----
    void paint(Gdiplus::Graphics& g, int width, int height);
    void capture_shot(const std::wstring& path, int width, int height);

    // ---- 输入 ----
    void handle_click(int px, int py);
    void handle_key(unsigned vk, bool ctrl);

    // ---- 时钟：now_ms 由调用方提供，窗口模式传 GetTickCount64()，截图模式传虚拟时间 ----
    void tick(std::uint64_t now_ms);

    void set_fast_mode(bool on) { fast_ = on; }
    void skip_animation();
    bool animation_running() const { return phase_ != Phase::Idle; }

    // 显示层当前画面所用的棋盘（验收/回归用：一手动画播完后必须等于模型棋盘）。
    const ViewBoard& displayed_board() const { return display_; }
    bool overlay_visible() const { return over_; }

    // 外部替换了模型状态（如 E 载入固定测试棋盘）后，让视图重新同步。
    void sync_from_model() { reset_view(); }

    // ---- 命中测试（纯函数，可单测）----
    static bool cell_at(int px, int py, Cell* out);
    static float cell_cx(int col);
    static float cell_cy(double row);

private:
    // GDI+ 会话必须最先构造、最后析构，保证字体、路径和位图先于 GdiplusShutdown 释放。
    struct GdiplusSession {
        ULONG_PTR token{};
        bool ok{false};
        GdiplusSession();
        ~GdiplusSession();
    };

    // 视图自己保存的一轮级联：消除坐标 + 补珠后的显示棋盘。
    struct ViewRound {
        std::vector<Cell> cleared;
        ViewBoard board{};
    };

    enum class Phase { Idle, Swap, Bounce, Clear, Fall };

    // 窗口
    static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    void on_paint();
    static void draw_text(Gdiplus::Graphics& g, const std::wstring& text,
                          const Gdiplus::Font* font, Gdiplus::RectF box,
                          Gdiplus::Color color, int align);

    // 绘制分层
    void draw_background(Gdiplus::Graphics& g, int width, int height) const;
    void draw_header(Gdiplus::Graphics& g) const;
    void draw_stats(Gdiplus::Graphics& g);
    void draw_board_panel(Gdiplus::Graphics& g) const;
    void draw_cells(Gdiplus::Graphics& g) const;
    void draw_gems(Gdiplus::Graphics& g);
    void draw_gem(Gdiplus::Graphics& g, float cx, float cy, ViewGem gem,
                  float alpha, float scale) const;
    void draw_selection(Gdiplus::Graphics& g) const;
    void draw_buttons(Gdiplus::Graphics& g) const;
    void draw_combo(Gdiplus::Graphics& g) const;
    void draw_footer(Gdiplus::Graphics& g) const;
    void draw_overlay(Gdiplus::Graphics& g, int width, int height) const;
    void draw_grid_debug(Gdiplus::Graphics& g) const;

    // 交互与动画流程
    bool on_button(int control);
    void on_cell(Cell cell);
    void commit_swap(Cell a, Cell b);
    void start_cascade_animation(BoardSnapshot swapped_board, CascadeRounds rounds);
    void advance_animation();
    void start_round(std::size_t index);
    void finish_turn();
    void refresh_stats();
    void reset_view();
    void render();
    void set_message(const std::wstring& message);
    float progress() const;
    float ease_out(float t) const;

    GdiplusSession gdiplus_;
    GameActions& game_;
    std::wstring hint_;

    HINSTANCE instance_{};
    HWND window_{};

    std::unique_ptr<Gdiplus::FontFamily> family_owner_;
    const Gdiplus::FontFamily* family_{};
    std::unique_ptr<Gdiplus::Font> font_title_;
    std::unique_ptr<Gdiplus::Font> font_sub_;
    std::unique_ptr<Gdiplus::Font> font_label_;
    std::unique_ptr<Gdiplus::Font> font_value_;
    std::unique_ptr<Gdiplus::Font> font_hint_;
    std::unique_ptr<Gdiplus::Font> font_button_;
    std::unique_ptr<Gdiplus::Font> font_over_;
    std::unique_ptr<Gdiplus::Font> font_big_;

    // 宝石上的字母用字形轮廓而不是 DrawString —— GDI+ 在缩放变换下渲染
    // 文字会出现镜像，用路径填充既绕开这个问题，也能跟着缩放走。
    std::array<Gdiplus::GraphicsPath, 6> letter_paths_;
    std::array<std::unique_ptr<Gdiplus::Bitmap>, 6> jewels_;
    TurnSummary summary_{};

    // 宝石单独合成到一块棋盘大小的图层上：新珠从棋盘上方落入时，
    // 超出棋盘的部分被那张位图自然裁掉，不依赖 SetClip 的坐标语义。
    std::unique_ptr<Gdiplus::Bitmap> gem_layer_;

    // 显示层状态（视图自己的副本，永远比模型"慢一步"）
    ViewBoard display_{};
    ViewBoard swap_before_{};
    ViewBoard swap_result_{};
    ViewBoard round_from_{};
    ViewBoard round_to_{};
    ViewBoard fall_from_{};
    std::vector<GemMotion> fall_motions_;
    std::vector<bool> fall_column_{};
    std::vector<Cell> cleared_;

    std::vector<ViewRound> rounds_;
    std::size_t round_index_{};

    Cell swap_a_{};
    Cell swap_b_{};

    Phase phase_{Phase::Idle};
    std::uint64_t now_ms_{};
    std::uint64_t phase_start_{};
    std::uint64_t phase_length_{};

    bool has_selection_{};
    Cell selected_{};
    Cell hover_{};
    bool has_hover_{};
    bool input_locked_{};
    bool over_{};
    bool fast_{};
    bool show_grid_{};

    int score_shown_{};
    int moves_shown_{};
    std::uint64_t score_changed_at_{};

    std::wstring message_;
    std::uint64_t message_until_{};
};

}  // namespace bejeweled
