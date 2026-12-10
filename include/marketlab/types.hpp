#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace marketlab {

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

inline constexpr std::uint32_t kMaxSymbols = 1024;
inline constexpr std::uint16_t kFeedPort = 9000;
inline constexpr std::size_t kQueueCapacity = 4096;

struct MarketUpdate {
    std::uint64_t capture_timestamp_ns{};
    std::uint64_t sequence{};
    std::uint32_t symbol_id{};
    std::uint64_t bid_price_ticks{};
    std::uint64_t ask_price_ticks{};
    std::uint32_t bid_size{};
    std::uint32_t ask_size{};
};

struct QueuedUpdate {
    MarketUpdate update{};
    TimePoint enqueued_at{};
};

enum class ApplyResult {
    applied,
    sequence_gap,
    duplicate_or_reordered,
    invalid
};

struct TopOfBook {
    std::uint64_t sequence{};
    std::uint64_t bid_price_ticks{};
    std::uint64_t ask_price_ticks{};
    std::uint32_t bid_size{};
    std::uint32_t ask_size{};
    bool initialized{};
};

}  // namespace marketlab
