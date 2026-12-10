#pragma once

#include <cstdint>
#include <span>

#include "marketlab/pcap.hpp"
#include "marketlab/types.hpp"

namespace marketlab {

enum class DecodeStatus {
    decoded,
    ignored_protocol,
    ignored_port,
    malformed
};

struct DecodeResult {
    DecodeStatus status{DecodeStatus::malformed};
    MarketUpdate update{};
};

[[nodiscard]] DecodeResult decode_packet(const CapturePacket& packet);

}  // namespace marketlab
