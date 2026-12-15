#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "marketlab/types.hpp"

namespace marketlab {

class TopOfBookView {
public:
    [[nodiscard]] ApplyResult apply(const MarketUpdate& update) noexcept;
    [[nodiscard]] std::size_t active_symbols() const noexcept;
    [[nodiscard]] std::size_t stale_symbols() const noexcept;
    [[nodiscard]] std::uint64_t checksum() const noexcept;

private:
    std::array<TopOfBook, kMaxSymbols> books_{};
};

}  // namespace marketlab
