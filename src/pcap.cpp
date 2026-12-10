#include "marketlab/pcap.hpp"

#include <array>
#include <limits>
#include <stdexcept>

namespace marketlab {
namespace {

std::uint16_t read_u16(const std::byte* data, PcapReader::ByteOrder order) {
    const auto a = std::to_integer<std::uint8_t>(data[0]);
    const auto b = std::to_integer<std::uint8_t>(data[1]);
    if (order == PcapReader::ByteOrder::little) {
        return static_cast<std::uint16_t>(a | (static_cast<std::uint16_t>(b) << 8));
    }
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(a) << 8) | b);
}

std::uint32_t read_u32(const std::byte* data, PcapReader::ByteOrder order) {
    std::uint32_t value{};
    if (order == PcapReader::ByteOrder::little) {
        for (int i = 3; i >= 0; --i) {
            value = (value << 8) | std::to_integer<std::uint8_t>(data[i]);
        }
    } else {
        for (int i = 0; i < 4; ++i) {
            value = (value << 8) | std::to_integer<std::uint8_t>(data[i]);
        }
    }
    return value;
}

bool read_exact(std::istream& input, std::byte* destination, std::size_t length) {
    input.read(reinterpret_cast<char*>(destination), static_cast<std::streamsize>(length));
    return input.gcount() == static_cast<std::streamsize>(length);
}

}  // namespace

PcapReader::PcapReader(const std::string& path) : input_(path, std::ios::binary) {
    if (!input_) {
        throw std::runtime_error("cannot open capture file: " + path);
    }

    std::array<std::byte, 24> header{};
    if (!read_exact(input_, header.data(), header.size())) {
        throw std::runtime_error("capture has a truncated global header");
    }

    const std::array<std::uint8_t, 4> magic{
        std::to_integer<std::uint8_t>(header[0]),
        std::to_integer<std::uint8_t>(header[1]),
        std::to_integer<std::uint8_t>(header[2]),
        std::to_integer<std::uint8_t>(header[3]),
    };

    if (magic == std::array<std::uint8_t, 4>{0xd4, 0xc3, 0xb2, 0xa1}) {
        byte_order_ = ByteOrder::little;
    } else if (magic == std::array<std::uint8_t, 4>{0xa1, 0xb2, 0xc3, 0xd4}) {
        byte_order_ = ByteOrder::big;
    } else if (magic == std::array<std::uint8_t, 4>{0x4d, 0x3c, 0xb2, 0xa1}) {
        byte_order_ = ByteOrder::little;
        nanosecond_resolution_ = true;
    } else if (magic == std::array<std::uint8_t, 4>{0xa1, 0xb2, 0x3c, 0x4d}) {
        byte_order_ = ByteOrder::big;
        nanosecond_resolution_ = true;
    } else {
        throw std::runtime_error("unsupported capture magic; expected classic PCAP");
    }

    const auto major = read_u16(header.data() + 4, byte_order_);
    const auto minor = read_u16(header.data() + 6, byte_order_);
    snap_length_ = read_u32(header.data() + 16, byte_order_);
    const auto link_type = read_u32(header.data() + 20, byte_order_);

    if (major != 2 || minor != 4) {
        throw std::runtime_error("unsupported PCAP version; expected 2.4");
    }
    if (snap_length_ == 0 || snap_length_ > packet_buffer_.size()) {
        throw std::runtime_error("invalid PCAP snapshot length");
    }
    if (link_type != 1) {
        throw std::runtime_error("unsupported PCAP link type; expected Ethernet");
    }
}

bool PcapReader::next(CapturePacket& packet) {
    std::array<std::byte, 16> record_header{};
    input_.read(reinterpret_cast<char*>(record_header.data()),
                static_cast<std::streamsize>(record_header.size()));
    const auto bytes_read = input_.gcount();

    if (bytes_read == 0 && input_.eof()) {
        return false;
    }
    if (bytes_read != static_cast<std::streamsize>(record_header.size())) {
        throw std::runtime_error("capture ends inside a packet header");
    }

    const auto seconds = read_u32(record_header.data(), byte_order_);
    const auto fraction = read_u32(record_header.data() + 4, byte_order_);
    const auto captured_length = read_u32(record_header.data() + 8, byte_order_);
    const auto original_length = read_u32(record_header.data() + 12, byte_order_);
    const std::uint32_t fraction_limit = nanosecond_resolution_ ? 1000000000U : 1000000U;

    if (fraction >= fraction_limit) {
        throw std::runtime_error("invalid PCAP timestamp fraction");
    }
    if (captured_length > snap_length_ || captured_length > packet_buffer_.size()
        || captured_length > original_length) {
        throw std::runtime_error("invalid PCAP packet length");
    }
    if (!read_exact(input_, packet_buffer_.data(), captured_length)) {
        throw std::runtime_error("capture ends inside a packet body");
    }

    const std::uint64_t fractional_ns = nanosecond_resolution_
        ? fraction
        : static_cast<std::uint64_t>(fraction) * 1000ULL;
    const auto whole_seconds_ns = static_cast<std::uint64_t>(seconds) * 1000000000ULL;
    packet.timestamp_ns = whole_seconds_ns + fractional_ns;
    packet.original_length = original_length;
    packet.bytes = std::span<const std::byte>(packet_buffer_.data(), captured_length);
    return true;
}

}  // namespace marketlab
