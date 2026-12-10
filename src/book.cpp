#include "marketlab/book.hpp"

namespace marketlab {

ApplyResult TopOfBookView::apply(const MarketUpdate& update) noexcept {
    if (update.symbol_id >= books_.size()
        || update.bid_price_ticks == 0
        || update.ask_price_ticks == 0
        || update.bid_price_ticks > update.ask_price_ticks
        || update.bid_size == 0
        || update.ask_size == 0) {
        return ApplyResult::invalid;
    }

    auto& book = books_[update.symbol_id];
    if (book.initialized && update.sequence <= book.sequence) {
        return ApplyResult::duplicate_or_reordered;
    }

    const bool gap = book.initialized && update.sequence != book.sequence + 1;
    book.sequence = update.sequence;
    book.bid_price_ticks = update.bid_price_ticks;
    book.ask_price_ticks = update.ask_price_ticks;
    book.bid_size = update.bid_size;
    book.ask_size = update.ask_size;
    book.initialized = true;
    return gap ? ApplyResult::sequence_gap : ApplyResult::applied;
}

std::size_t TopOfBookView::active_symbols() const noexcept {
    std::size_t count = 0;
    for (const auto& book : books_) {
        count += book.initialized ? 1U : 0U;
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
        if (!book.initialized) {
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
