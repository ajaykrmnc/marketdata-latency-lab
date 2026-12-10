#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <span>
#include <string>

namespace marketlab {

struct CapturePacket {
    std::span<const std::byte> bytes;
    std::uint64_t timestamp_ns{};
    std::uint32_t original_length{};
};

class PcapReader {
public:
    enum class ByteOrder { little, big };

    explicit PcapReader(const std::string& path);
    [[nodiscard]] bool next(CapturePacket& packet);

private:
    std::ifstream input_;
    ByteOrder byte_order_{ByteOrder::little};
    bool nanosecond_resolution_{};
    std::uint32_t snap_length_{};
    std::array<std::byte, 65536> packet_buffer_{};
};

}  // namespace marketlab
