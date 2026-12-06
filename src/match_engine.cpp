#include "bejeweled/match_engine.hpp"

#include <stdexcept>

namespace bejeweled {

MatchEngine::MatchEngine(BoardOperations& board) : board_(board) {}

std::vector<Cell> MatchEngine::find_matches([[maybe_unused]] const BoardSnapshot& board) {
    // TODO(B) 扫描各行与各列，把所有长度至少为 3 的连续同类段标到同一矩阵，汇总去重坐标。
    throw std::logic_error("Implement MatchEngine::find_matches");
}

CascadeRounds MatchEngine::resolve_swap(
    [[maybe_unused]] const BoardSnapshot& board,
    [[maybe_unused]] Cell first,
    [[maybe_unused]] Cell second) {
    // TODO(B) 拒绝越界和非相邻交换。试交换后无匹配时返回空向量。
    // 对每轮匹配，用队列处理待消除格，调用棋盘的下落补珠，再扫描直到稳定。
    throw std::logic_error("Implement MatchEngine::resolve_swap");
}

bool MatchEngine::has_legal_move([[maybe_unused]] const BoardSnapshot& board) const {
    // TODO(B) 枚举每格向右和向下的相邻交换，找到可形成三连的走法就返回 true。
    // 试算只调用 swap 和 find_matches，保持输入棋盘与补珠序列。
    throw std::logic_error("Implement MatchEngine::has_legal_move");
}

}  // namespace bejeweled
