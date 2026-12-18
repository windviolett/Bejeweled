#include "bejeweled/match_engine.hpp"

#include <array>
#include <queue>
#include <utility>
#include <vector>

namespace bejeweled {
namespace {

// 匹配的最小长度：横向或纵向连续 3 颗及以上同色宝石才算三连。
constexpr int kMinRunLength = 3;

// 级联保护上限。如果补珠序列被人为构造得"怎么补都能凑出三连"，
// 没有上限就会死循环。正常 6x6 每轮最多消 36 颗，64 轮远大于实际需要。
constexpr int kMaxCascadeRounds = 64;

bool in_bounds(Cell cell) noexcept {
    return cell.row >= 0 && cell.row < kBoardSize &&
           cell.col >= 0 && cell.col < kBoardSize;
}

// "相邻"只认上下左右四邻：同行且列差 1，或同列且行差 1。
// 对角线、隔一格、同一个格子都不算。
bool adjacent(Cell first, Cell second) noexcept {
    const int dr = first.row - second.row;
    const int dc = first.col - second.col;
    return (dr == 0 && (dc == 1 || dc == -1)) ||
           (dc == 0 && (dr == 1 || dr == -1));
}

}  // namespace

// 扫描整块棋盘，返回本轮应该消除的所有坐标（已去重）。
//
// 做法：先按行扫，再按列扫；每发现一段长度 >= kMinRunLength 的连续同色，
// 就把段内每个格子"入队"。入队前先查标记矩阵，已经标记过的直接跳过。
// 十字交叉的中心格会被行扫描先标记，列扫描再遇到时就不会重复入队 ——
// 这就是"同一格每轮只消除一次"的全部实现。
//
// 产出顺序是固定的，测试才能直接断言：
//   先输出横向匹配（按行号升序，同一行内按列升序），
//   再输出纵向匹配中尚未被横向覆盖的格子（按列号升序，同一列内按行升序）。
std::vector<Cell> MatchEngine::find_matches(const BoardSnapshot& board) {
    std::array<std::array<bool, kBoardSize>, kBoardSize> marked{};
    std::queue<Cell> pending;

    const auto enqueue = [&pending, &marked](int row, int col) {
        if (marked[row][col]) {
            return;
        }
        marked[row][col] = true;
        pending.push(Cell{row, col});
    };

    for (int row = 0; row < kBoardSize; ++row) {
        int col = 0;
        while (col < kBoardSize) {
            int end = col + 1;
            while (end < kBoardSize && board[row][end] == board[row][col]) {
                ++end;
            }
            if (end - col >= kMinRunLength) {
                for (int k = col; k < end; ++k) {
                    enqueue(row, k);
                }
            }
            col = end;
        }
    }

    for (int col = 0; col < kBoardSize; ++col) {
        int row = 0;
        while (row < kBoardSize) {
            int end = row + 1;
            while (end < kBoardSize && board[end][col] == board[row][col]) {
                ++end;
            }
            if (end - row >= kMinRunLength) {
                for (int k = row; k < end; ++k) {
                    enqueue(k, col);
                }
            }
            row = end;
        }
    }

    std::vector<Cell> cleared;
    cleared.reserve(pending.size());
    while (!pending.empty()) {
        cleared.push_back(pending.front());
        pending.pop();
    }
    return cleared;
}

MatchEngine::MatchEngine(BoardOperations& board) : board_(board) {}

// 语义：交换 -> 扫描 -> 有匹配则消除并补珠 -> 再扫描，直到没有新匹配。
//
// 返回空 vector 只表示"这次交换不成立"（交换后立刻没有三连），
// 不是错误、不抛异常、不修改输入、不消耗补珠序列（因为根本没调补珠）。
//
// 越界坐标、同一个格子、非相邻坐标也走同一条"无效"路径：
// 引擎不替调用方抛异常，防御性地当作无效交换处理。
CascadeRounds MatchEngine::resolve_swap(const BoardSnapshot& board, Cell first,
                                        Cell second) {
    CascadeRounds rounds;

    // 先挡住非法坐标和不相邻的交换，再交给 BoardOperations::swap。
    // 这样 A 的 swap 只会收到合法坐标，不会触发其越界保护。
    if (!in_bounds(first) || !in_bounds(second) || !adjacent(first, second)) {
        return rounds;
    }

    BoardSnapshot current = board_.swap(board, first, second);

    for (int round = 0; round < kMaxCascadeRounds; ++round) {
        std::vector<Cell> cleared = find_matches(current);
        if (cleared.empty()) {
            // 第一轮就空：交换无效；后续轮空：级联自然结束。
            break;
        }
        // 每轮恰好调用一次补珠，调用顺序与 rounds 的顺序一一对应。
        current = board_.drop_and_refill(current, cleared);
        rounds.push_back(CascadeRound{std::move(cleared), current});
    }

    return rounds;
}

// 语义：存在任意一对上下左右相邻的格子，交换后能立刻形成三连，就返回 true。
//
// 只枚举每格向"右"和向"下"两个方向，一共 60 对，保证每对相邻格只试一次。
// 试算只调用 BoardOperations::swap 和 find_matches：
// ① 判断一步棋有没有效，只需要看交换后是否立刻出现三连，与补珠无关；
// ② 绝不调用 drop_and_refill，检测操作不产生副作用，不偷吃补珠序列。
//
// 注意：C++ 里引用成员不受外层 const 影响，编译器并不会拦住你在 const 函数里
// 调非 const 的 board_ 方法，这条约束靠代码结构（本函数不会碰补珠）和测试保证。
bool MatchEngine::has_legal_move(const BoardSnapshot& board) const {
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            if (col + 1 < kBoardSize) {
                const BoardSnapshot probe =
                    board_.swap(board, Cell{row, col}, Cell{row, col + 1});
                if (!find_matches(probe).empty()) {
                    return true;
                }
            }
            if (row + 1 < kBoardSize) {
                const BoardSnapshot probe =
                    board_.swap(board, Cell{row, col}, Cell{row + 1, col});
                if (!find_matches(probe).empty()) {
                    return true;
                }
            }
        }
    }

    return false;
}

}  // namespace bejeweled
