#include "marketlab/book.hpp"

#include <cstdlib>
#include <iostream>

using namespace marketlab;

namespace {

MarketUpdate update(unsigned symbol, unsigned seq, UpdateKind kind, unsigned bid, unsigned ask) {
    return {0, seq, symbol, bid, ask, bid == 0 ? 0U : 10U, ask == 0 ? 0U : 10U, kind};
}

void require(bool passed, const char* description) {
    if (!passed) {
        std::cerr << description << '\n';
        std::exit(1);
    }
}

}  // namespace

int main() {
    TopOfBookView book;
    require(book.apply(update(0, 1, UpdateKind::snapshot, 100, 110)) == ApplyResult::snapshot_applied,
            "snapshot must initialize the book");
    require(book.apply(update(1, 1, UpdateKind::snapshot, 200, 210)) == ApplyResult::snapshot_applied,
            "second symbol must initialize independently");
    require(book.apply(update(0, 3, UpdateKind::bid, 101, 0)) == ApplyResult::gap_requires_snapshot,
            "missing sequence must block the delta");
    require(book.active_symbols() == 1 && book.stale_symbols() == 1,
            "only the affected symbol must be stale");
    require(book.apply(update(0, 4, UpdateKind::ask, 0, 112)) == ApplyResult::awaiting_snapshot,
            "later delta must be suppressed");
    require(book.apply(update(0, 3, UpdateKind::snapshot, 101, 110)) == ApplyResult::duplicate_or_reordered,
            "snapshot below the observed watermark must be rejected");
    require(book.apply(update(0, 4, UpdateKind::snapshot, 101, 112)) == ApplyResult::snapshot_recovered,
            "snapshot at the recovery watermark must be accepted");
    require(book.apply(update(0, 4, UpdateKind::snapshot, 101, 112)) == ApplyResult::duplicate_or_reordered,
            "equivalent snapshot after recovery must be rejected");
    require(book.apply(update(0, 5, UpdateKind::bid, 102, 0)) == ApplyResult::applied,
            "contiguous delta must apply after recovery");
    require(book.active_symbols() == 2 && book.stale_symbols() == 0,
            "recovery must restore the affected symbol");

    TopOfBookView oracle;
    require(oracle.apply(update(0, 5, UpdateKind::snapshot, 102, 112)) == ApplyResult::snapshot_applied
            && oracle.apply(update(1, 1, UpdateKind::snapshot, 200, 210)) == ApplyResult::snapshot_applied
            && oracle.checksum() == book.checksum(),
            "recovered contents must match a full state oracle");

    require(book.apply(update(0, 6, UpdateKind::ask, 0, 1)) == ApplyResult::invalid,
            "crossed delta must be invalid");
    require(book.stale_symbols() == 1 && book.active_symbols() == 1,
            "invalid delta must invalidate only its symbol");
    require(book.apply(update(0, 6, UpdateKind::snapshot, 102, 112)) == ApplyResult::snapshot_recovered,
            "valid snapshot must repair invalid delta state");

    TopOfBookView legacy;
    require(legacy.apply(update(0, 1, UpdateKind::absolute, 100, 110)) == ApplyResult::applied
            && legacy.apply(update(0, 3, UpdateKind::absolute, 103, 113)) == ApplyResult::sequence_gap
            && legacy.active_symbols() == 1 && legacy.stale_symbols() == 0,
            "legacy full quotes must still apply across gaps");
}
