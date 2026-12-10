#pragma once

#include <string>

#include "marketlab/metrics.hpp"

namespace marketlab {

enum class OverflowMode { backpressure, drop_new };

struct ReplayOptions {
    OverflowMode overflow{OverflowMode::backpressure};
};

[[nodiscard]] ReplaySummary replay_capture(const std::string& path, ReplayOptions options);

}  // namespace marketlab
