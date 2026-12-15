#pragma once

#include <cstdint>
#include <string>

namespace marketlab {

struct GeneratorOptions {
    std::uint64_t events{100000};
    std::uint32_t symbols{16};
    std::uint64_t gap_at{};
    bool inject_gap{};
    std::uint64_t invalid_at{};
    bool inject_invalid{};
    std::uint64_t snapshot_every{};
};

void generate_capture(const std::string& path, const GeneratorOptions& options);

}  // namespace marketlab
