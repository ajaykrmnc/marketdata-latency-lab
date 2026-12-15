#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace marketlab {

class LogHistogram {
public:
    void record(std::uint64_t nanoseconds) noexcept;
    [[nodiscard]] std::uint64_t count() const noexcept { return count_; }
    [[nodiscard]] std::uint64_t maximum() const noexcept { return maximum_; }
    [[nodiscard]] std::uint64_t percentile_upper_bound(double percentile) const noexcept;

private:
    std::array<std::uint64_t, 64> buckets_{};
    std::uint64_t count_{};
    std::uint64_t maximum_{};
};

struct ReplaySummary {
    std::uint64_t packets{};
    std::uint64_t decoded{};
    std::uint64_t ignored_protocol{};
    std::uint64_t ignored_port{};
    std::uint64_t malformed{};
    std::uint64_t processed{};
    std::uint64_t sequence_gaps{};
    std::uint64_t deltas_blocked{};
    std::uint64_t snapshots_applied{};
    std::uint64_t books_recovered{};
    std::uint64_t duplicate_or_reordered{};
    std::uint64_t invalid_updates{};
    std::uint64_t dropped{};
    std::uint64_t producer_backpressure{};
    std::uint64_t elapsed_ns{};
    std::uint64_t active_symbols{};
    std::uint64_t stale_symbols{};
    std::uint64_t book_checksum{};
    LogHistogram queue_residence;
    LogHistogram apply_time;
};

[[nodiscard]] std::string format_summary(const ReplaySummary& summary, bool json);

}  // namespace marketlab
