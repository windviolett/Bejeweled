#include "bejeweled/match_engine.hpp"

#include <stdexcept>

namespace bejeweled {

CascadeRounds MatchEngine::resolve_swap(const BoardSnapshot&, Cell, Cell) {
    // TODO(B): Validate adjacency, queue unique matched cells, and resolve cascade rounds.
    throw std::logic_error("General swap resolution is a team task");
}

bool MatchEngine::has_legal_move(const BoardSnapshot&) const {
    // TODO(B): Probe adjacent swaps without drawing any new gems.
    throw std::logic_error("General legal-move detection is a team task");
}

}  // namespace bejeweled
