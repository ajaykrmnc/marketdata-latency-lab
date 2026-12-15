#pragma once

#include <cstdint>
#include <string>

#include "marketlab/metrics.hpp"

namespace marketlab {

enum class OverflowMode { backpressure, drop_new };

struct ReplayOptions {
    OverflowMode overflow{OverflowMode::backpressure};
    std::uint64_t stall_every{};
    std::uint64_t stall_us{};
};

[[nodiscard]] ReplaySummary replay_capture(const std::string& path, ReplayOptions options);

}  // namespace marketlab
