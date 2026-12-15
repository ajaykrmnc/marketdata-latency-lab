#include "marketlab/book.hpp"

namespace marketlab {

ApplyResult TopOfBookView::apply(const MarketUpdate& update) noexcept {
    if (update.symbol_id >= books_.size() || update.sequence == 0) {
        return ApplyResult::invalid;
    }

    auto& book = books_[update.symbol_id];
    const bool bid_only = update.kind == UpdateKind::bid;
    const bool ask_only = update.kind == UpdateKind::ask;
    const bool incremental = bid_only || ask_only;
    const bool snapshot = update.kind == UpdateKind::snapshot;
    const std::uint64_t bid = ask_only ? book.bid_price_ticks : update.bid_price_ticks;
    const std::uint64_t ask = bid_only ? book.ask_price_ticks : update.ask_price_ticks;
    const std::uint32_t bid_size = ask_only ? book.bid_size : update.bid_size;
    const std::uint32_t ask_size = bid_only ? book.ask_size : update.ask_size;
    const bool valid = bid != 0 && ask != 0 && bid <= ask && bid_size != 0 && ask_size != 0;

    if (!incremental && !valid) {
        return ApplyResult::invalid;
    }
    if (update.sequence < book.sequence
        || (update.sequence == book.sequence && !(snapshot && book.stale))) {
        return ApplyResult::duplicate_or_reordered;
    }

    const bool gap = book.initialized && update.sequence - book.sequence > 1;
    if (incremental && (book.stale || !book.initialized || gap || !valid)) {
        // Once continuity is lost, deltas only advance the recovery watermark.
        const bool first_gap = gap && !book.stale;
        const bool invalid_quote = !book.stale && book.initialized && !gap && !valid;
        book.stale = true;
        book.sequence = update.sequence;
        if (invalid_quote) {
            return ApplyResult::invalid;
        }
        return first_gap ? ApplyResult::gap_requires_snapshot : ApplyResult::awaiting_snapshot;
    }

    const bool recovered = book.stale;
    book = {update.sequence, bid, ask, bid_size, ask_size, true, false};
    if (recovered) {
        return ApplyResult::snapshot_recovered;
    }
    if (snapshot) {
        return gap ? ApplyResult::snapshot_after_gap : ApplyResult::snapshot_applied;
    }
    return gap ? ApplyResult::sequence_gap : ApplyResult::applied;
}

std::size_t TopOfBookView::active_symbols() const noexcept {
    std::size_t count = 0;
    for (const auto& book : books_) {
        count += book.initialized && !book.stale ? 1U : 0U;
    }
    return count;
}

std::size_t TopOfBookView::stale_symbols() const noexcept {
    std::size_t count = 0;
    for (const auto& book : books_) {
        count += book.stale ? 1U : 0U;
    }
    return count;
}

std::uint64_t TopOfBookView::checksum() const noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    const auto mix = [&hash](std::uint64_t value) {
        constexpr std::uint64_t local_prime = 1099511628211ULL;
        for (unsigned i = 0; i < 8; ++i) {
            hash ^= static_cast<std::uint8_t>(value & 0xffU);
            hash *= local_prime;
            value >>= 8;
        }
    };

    for (std::size_t i = 0; i < books_.size(); ++i) {
        const auto& book = books_[i];
        if (!book.initialized || book.stale) {
            continue;
        }
        mix(i);
        mix(book.sequence);
        mix(book.bid_price_ticks);
        mix(book.ask_price_ticks);
        mix(book.bid_size);
        mix(book.ask_size);
    }
    return hash;
}

}  // namespace marketlab
