#include "marketlab/decoder.hpp"

#include <cstddef>
#include <cstdint>

namespace marketlab {
namespace {

std::uint8_t u8(std::span<const std::byte> bytes, std::size_t offset) {
    return std::to_integer<std::uint8_t>(bytes[offset]);
}

std::uint16_t be16(std::span<const std::byte> bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(u8(bytes, offset)) << 8)
        | u8(bytes, offset + 1));
}

std::uint32_t be32(std::span<const std::byte> bytes, std::size_t offset) {
    std::uint32_t value{};
    for (std::size_t i = 0; i < 4; ++i) {
        value = (value << 8) | u8(bytes, offset + i);
    }
    return value;
}

std::uint64_t be64(std::span<const std::byte> bytes, std::size_t offset) {
    std::uint64_t value{};
    for (std::size_t i = 0; i < 8; ++i) {
        value = (value << 8) | u8(bytes, offset + i);
    }
    return value;
}

DecodeResult malformed() {
    return {DecodeStatus::malformed, {}};
}

}  // namespace

DecodeResult decode_packet(const CapturePacket& packet) {
    const auto bytes = packet.bytes;
    if (bytes.size() < 14) {
        return malformed();
    }

    std::size_t offset = 14;
    auto ether_type = be16(bytes, 12);
    for (int tags = 0; tags < 2 && (ether_type == 0x8100 || ether_type == 0x88a8); ++tags) {
        if (bytes.size() < offset + 4) {
            return malformed();
        }
        ether_type = be16(bytes, offset + 2);
        offset += 4;
    }
    if (ether_type != 0x0800) {
        return {DecodeStatus::ignored_protocol, {}};
    }
    if (bytes.size() < offset + 20) {
        return malformed();
    }

    const auto version_ihl = u8(bytes, offset);
    const auto version = version_ihl >> 4;
    const auto ip_header_length = static_cast<std::size_t>(version_ihl & 0x0fU) * 4;
    if (version != 4 || ip_header_length < 20 || bytes.size() < offset + ip_header_length) {
        return malformed();
    }

    const auto ip_total_length = be16(bytes, offset + 2);
    if (ip_total_length < ip_header_length + 8 || bytes.size() < offset + ip_total_length) {
        return malformed();
    }

    const auto fragment = be16(bytes, offset + 6);
    constexpr std::uint16_t kMoreFragments = 0x2000;
    constexpr std::uint16_t kFragmentOffset = 0x1fff;
    if ((fragment & (kMoreFragments | kFragmentOffset)) != 0) {
        return malformed();
    }
    if (u8(bytes, offset + 9) != 17) {
        return {DecodeStatus::ignored_protocol, {}};
    }

    const auto udp_offset = offset + ip_header_length;
    const auto udp_length = be16(bytes, udp_offset + 4);
    if (udp_length < 8 || udp_length > ip_total_length - ip_header_length) {
        return malformed();
    }
    if (be16(bytes, udp_offset + 2) != kFeedPort) {
        return {DecodeStatus::ignored_port, {}};
    }

    const auto payload_offset = udp_offset + 8;
    const auto payload_length = static_cast<std::size_t>(udp_length - 8);
    if (payload_length != 44) {
        return malformed();
    }

    const auto payload = bytes.subspan(payload_offset, payload_length);
    const auto kind = u8(payload, 5);
    if (u8(payload, 0) != 'M' || u8(payload, 1) != 'D'
        || u8(payload, 2) != 'F' || u8(payload, 3) != '1'
        || u8(payload, 4) != 1 || kind < static_cast<std::uint8_t>(UpdateKind::absolute)
        || kind > static_cast<std::uint8_t>(UpdateKind::snapshot) || be16(payload, 6) != 0) {
        return malformed();
    }

    MarketUpdate update;
    update.capture_timestamp_ns = packet.timestamp_ns;
    update.sequence = be64(payload, 8);
    update.symbol_id = be32(payload, 16);
    update.bid_price_ticks = be64(payload, 20);
    update.ask_price_ticks = be64(payload, 28);
    update.bid_size = be32(payload, 36);
    update.ask_size = be32(payload, 40);
    update.kind = static_cast<UpdateKind>(kind);
    if (update.sequence == 0 || update.symbol_id >= kMaxSymbols
        || (update.kind == UpdateKind::bid && (update.ask_price_ticks != 0 || update.ask_size != 0))
        || (update.kind == UpdateKind::ask && (update.bid_price_ticks != 0 || update.bid_size != 0))) {
        return malformed();
    }
    return {DecodeStatus::decoded, update};
}

}  // namespace marketlab
