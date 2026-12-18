#include "fake_game_actions.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace bejeweled {
namespace {

constexpr std::array kGems{Gem::red, Gem::green, Gem::yellow, Gem::purple, Gem::blue};

Gem random_gem(std::uint32_t& rng) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return kGems[static_cast<std::size_t>(rng % kGems.size())];
}

bool in_bounds(Cell cell) {
    return cell.row >= 0 && cell.row < kBoardSize && cell.col >= 0 && cell.col < kBoardSize;
}

bool adjacent(Cell first, Cell second) {
    if (!in_bounds(first) || !in_bounds(second)) return false;
    const int dr = first.row - second.row;
    const int dc = first.col - second.col;
    return (dr == 0 && (dc == 1 || dc == -1)) || (dc == 0 && (dr == 1 || dr == -1));
}

}  // namespace

FakeGameActions::FakeGameActions() {
    new_game();
}

void FakeGameActions::new_game() {
    while (!history_.empty()) history_.pop();
    refill_.clear();
    refill_pos_ = 0;
    rng_ = 0x5EED1234u;
    state_ = GameState{};
    state_.moves_left = kStartMoves;
    generate_board();
    state_.finished = !find_legal_move(nullptr, nullptr);
}

void FakeGameActions::load_board(const BoardSnapshot& board, std::vector<Gem> refill) {
    while (!history_.empty()) history_.pop();
    state_ = GameState{};
    state_.board = board;
    state_.moves_left = kStartMoves;
    refill_ = std::move(refill);
    refill_pos_ = 0;
    rng_ = 0x5EED1234u;
}

CascadeRounds FakeGameActions::try_swap(Cell first, Cell second) {
    if (state_.finished) return {};
    if (!in_bounds(first) || !in_bounds(second) || !adjacent(first, second)) return {};

    BoardSnapshot work = state_.board;
    std::swap(work[first.row][first.col], work[second.row][second.col]);

    CascadeRounds rounds = resolve(work);
    if (rounds.empty()) return {};  // 无效交换：模型保持原样

    history_.push(state_);

    int cleared_count = 0;
    for (const CascadeRound& round : rounds) {
        cleared_count += static_cast<int>(round.cleared.size());
    }
    state_.board = work;
    state_.score += cleared_count * kScorePerGem;
    state_.moves_left -= 1;
    state_.finished = state_.moves_left <= 0 || !find_legal_move(nullptr, nullptr);
    return rounds;
}

bool FakeGameActions::undo() {
    if (history_.empty()) return false;
    state_ = history_.top();
    history_.pop();
    return true;
}

CascadeRounds FakeGameActions::resolve(BoardSnapshot& board) {
    CascadeRounds rounds;
    for (int guard = 0; guard < 64; ++guard) {
        std::vector<Cell> cells = find_matches(board);
        if (cells.empty()) break;
        drop_and_refill(board, cells);
        rounds.push_back(CascadeRound{std::move(cells), board});
    }
    return rounds;
}

std::vector<Cell> FakeGameActions::find_matches(const BoardSnapshot& board) const {
    std::array<std::array<bool, kBoardSize>, kBoardSize> mark{};
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize;) {
            const Gem value = board[r][c];
            int end = c + 1;
            while (end < kBoardSize && board[r][end] == value) ++end;
            if (end - c >= 3) {
                for (int k = c; k < end; ++k) mark[r][k] = true;
            }
            c = end;
        }
    }
    for (int c = 0; c < kBoardSize; ++c) {
        for (int r = 0; r < kBoardSize;) {
            const Gem value = board[r][c];
            int end = r + 1;
            while (end < kBoardSize && board[end][c] == value) ++end;
            if (end - r >= 3) {
                for (int k = r; k < end; ++k) mark[k][c] = true;
            }
            r = end;
        }
    }
    std::vector<Cell> cells;
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            if (mark[r][c]) cells.push_back(Cell{r, c});
        }
    }
    return cells;
}

void FakeGameActions::drop_and_refill(BoardSnapshot& board, const std::vector<Cell>& cleared) {
    bool marked[kBoardSize][kBoardSize] = {};
    for (const Cell& cell : cleared) marked[cell.row][cell.col] = true;

    for (int c = 0; c < kBoardSize; ++c) {
        std::array<Gem, kBoardSize> column{};
        int count = 0;
        for (int r = kBoardSize - 1; r >= 0; --r) {
            if (!marked[r][c]) column[count++] = board[r][c];
        }
        int write_row = kBoardSize - 1;
        // 幸存者按原相对顺序落到底部。
        for (int i = 0; i < count; ++i) {
            board[write_row--][c] = column[i];
        }
        // 补珠：同列从最上面一行开始，自上而下。
        for (int r = 0; r <= write_row; ++r) {
            board[r][c] = next_refill();
        }
    }
}

bool FakeGameActions::find_legal_move(Cell* outA, Cell* outB) const {
    for (int r = 0; r < kBoardSize; ++r) {
        for (int c = 0; c < kBoardSize; ++c) {
            const Cell a{r, c};
            const Cell right{r, c + 1};
            const Cell down{r + 1, c};
            for (const Cell& b : {right, down}) {
                if (!in_bounds(b)) continue;
                BoardSnapshot probe = state_.board;
                std::swap(probe[a.row][a.col], probe[b.row][b.col]);
                if (!find_matches(probe).empty()) {
                    if (outA != nullptr) *outA = a;
                    if (outB != nullptr) *outB = b;
                    return true;
                }
            }
        }
    }
    return false;
}

Gem FakeGameActions::next_refill() {
    if (refill_pos_ < refill_.size()) return refill_[refill_pos_++];
    return random_gem(rng_);
}

void FakeGameActions::generate_board() {
    for (int attempt = 0; attempt < 400; ++attempt) {
        BoardSnapshot board{};
        for (int r = 0; r < kBoardSize; ++r) {
            for (int c = 0; c < kBoardSize; ++c) {
                Gem chosen = Gem::red;
                for (int tries = 0; tries < 40; ++tries) {
                    const Gem candidate = random_gem(rng_);
                    if (c >= 2 && board[r][c - 1] == candidate && board[r][c - 2] == candidate)
                        continue;
                    if (r >= 2 && board[r - 1][c] == candidate && board[r - 2][c] == candidate)
                        continue;
                    chosen = candidate;
                    break;
                }
                board[r][c] = chosen;
            }
        }
        state_.board = board;
        if (find_matches(board).empty() && find_legal_move(nullptr, nullptr)) return;
    }
    state_.finished = true;
}

}  // namespace bejeweled
