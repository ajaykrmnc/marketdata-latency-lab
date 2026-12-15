#include "marketlab/generator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <ostream>
#include <span>
#include <stdexcept>
#include <vector>

#include "marketlab/types.hpp"

namespace marketlab {
namespace {

void write_u16(std::ostream& output, std::uint16_t value) {
    const std::array<char, 2> bytes{
        static_cast<char>(value & 0xffU),
        static_cast<char>((value >> 8) & 0xffU),
    };
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void write_u32(std::ostream& output, std::uint32_t value) {
    const std::array<char, 4> bytes{
        static_cast<char>(value & 0xffU),
        static_cast<char>((value >> 8) & 0xffU),
        static_cast<char>((value >> 16) & 0xffU),
        static_cast<char>((value >> 24) & 0xffU),
    };
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void put_be16(std::span<std::byte> output, std::size_t offset, std::uint16_t value) {
    output[offset] = static_cast<std::byte>((value >> 8) & 0xffU);
    output[offset + 1] = static_cast<std::byte>(value & 0xffU);
}

void put_be32(std::span<std::byte> output, std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        const auto shift = static_cast<unsigned>((3 - i) * 8);
        output[offset + i] = static_cast<std::byte>((value >> shift) & 0xffU);
    }
}

void put_be64(std::span<std::byte> output, std::size_t offset, std::uint64_t value) {
    for (std::size_t i = 0; i < 8; ++i) {
        const auto shift = static_cast<unsigned>((7 - i) * 8);
        output[offset + i] = static_cast<std::byte>((value >> shift) & 0xffU);
    }
}

std::uint16_t ipv4_checksum(std::span<const std::byte> header) {
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i < header.size(); i += 2) {
        const auto high = std::to_integer<std::uint8_t>(header[i]);
        const auto low = std::to_integer<std::uint8_t>(header[i + 1]);
        sum += (static_cast<std::uint32_t>(high) << 8) | low;
    }
    while ((sum >> 16) != 0) {
        sum = (sum & 0xffffU) + (sum >> 16);
    }
    return static_cast<std::uint16_t>(~sum);
}

std::array<std::byte, 86> make_frame(std::uint32_t symbol, std::uint64_t sequence,
                                     UpdateKind kind, bool invalid) {
    std::array<std::byte, 86> frame{};
    const std::array<std::uint8_t, 12> mac{
        0x02, 0x00, 0x00, 0x00, 0x00, 0x01,
        0x02, 0x00, 0x00, 0x00, 0x00, 0x02,
    };
    for (std::size_t i = 0; i < mac.size(); ++i) {
        frame[i] = static_cast<std::byte>(mac[i]);
    }
    put_be16(frame, 12, 0x0800);

    constexpr std::size_t ip = 14;
    frame[ip] = std::byte{0x45};
    put_be16(frame, ip + 2, 72);
    put_be16(frame, ip + 4, static_cast<std::uint16_t>(sequence & 0xffffU));
    put_be16(frame, ip + 6, 0x4000);
    frame[ip + 8] = std::byte{64};
    frame[ip + 9] = std::byte{17};
    frame[ip + 12] = std::byte{10};
    frame[ip + 13] = std::byte{0};
    frame[ip + 14] = std::byte{0};
    frame[ip + 15] = std::byte{1};
    frame[ip + 16] = std::byte{239};
    frame[ip + 17] = std::byte{1};
    frame[ip + 18] = std::byte{1};
    frame[ip + 19] = std::byte{1};
    put_be16(frame, ip + 10, ipv4_checksum(std::span<const std::byte>(frame).subspan(ip, 20)));

    constexpr std::size_t udp = 34;
    put_be16(frame, udp, 40000);
    put_be16(frame, udp + 2, kFeedPort);
    put_be16(frame, udp + 4, 52);
    put_be16(frame, udp + 6, 0);  // UDP checksum is optional for IPv4.

    constexpr std::size_t payload = 42;
    frame[payload] = std::byte{'M'};
    frame[payload + 1] = std::byte{'D'};
    frame[payload + 2] = std::byte{'F'};
    frame[payload + 3] = std::byte{'1'};
    frame[payload + 4] = std::byte{1};
    frame[payload + 5] = static_cast<std::byte>(kind);
    put_be16(frame, payload + 6, 0);
    put_be64(frame, payload + 8, sequence);
    put_be32(frame, payload + 16, symbol);

    const bool legacy = kind == UpdateKind::absolute;
    const auto bid_sequence = legacy || sequence == 1 ? sequence : sequence - sequence % 2;
    const auto ask_sequence = legacy ? sequence : sequence - (sequence % 2 == 0 ? 1 : 0);
    const std::uint64_t bid = invalid ? 200000 : 100000 + (bid_sequence % 1000);
    const std::uint64_t ask = invalid ? 1
        : legacy ? bid + 2 : 102000 + (ask_sequence % 1000);
    if (kind != UpdateKind::ask) {
        put_be64(frame, payload + 20, bid);
        put_be32(frame, payload + 36, 10 + static_cast<std::uint32_t>(bid_sequence % 500));
    }
    if (kind != UpdateKind::bid) {
        put_be64(frame, payload + 28, ask);
        put_be32(frame, payload + 40, 12 + static_cast<std::uint32_t>(ask_sequence % 400));
    }
    return frame;
}

}  // namespace

void generate_capture(const std::string& path, const GeneratorOptions& options) {
    if (options.events == 0 || options.events > 100000000ULL) {
        throw std::invalid_argument("event count must be between 1 and 100000000");
    }
    if (options.symbols == 0 || options.symbols > kMaxSymbols) {
        throw std::invalid_argument("symbol count must be between 1 and 1024");
    }
    if (options.inject_gap && options.gap_at >= options.events) {
        throw std::invalid_argument("gap index must be inside the generated capture");
    }
    if (options.inject_gap && options.gap_at < options.symbols) {
        throw std::invalid_argument("gap index must follow the first update for its symbol");
    }
    if (options.inject_invalid && options.invalid_at >= options.events) {
        throw std::invalid_argument("invalid index must be inside the generated capture");
    }
    if (options.snapshot_every == 1) {
        throw std::invalid_argument("snapshot interval must be at least 2");
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("cannot create capture file: " + path);
    }

    const std::array<char, 4> magic{static_cast<char>(0xd4), static_cast<char>(0xc3),
                                    static_cast<char>(0xb2), static_cast<char>(0xa1)};
    output.write(magic.data(), static_cast<std::streamsize>(magic.size()));
    write_u16(output, 2);
    write_u16(output, 4);
    write_u32(output, 0);
    write_u32(output, 0);
    write_u32(output, 65535);
    write_u32(output, 1);  // LINKTYPE_ETHERNET.

    std::vector<std::uint64_t> sequences(options.symbols, 0);
    for (std::uint64_t index = 0; index < options.events; ++index) {
        const auto symbol = static_cast<std::uint32_t>(index % options.symbols);
        auto sequence = ++sequences[symbol];
        auto kind = UpdateKind::absolute;
        if (options.snapshot_every != 0) {
            kind = (sequence - 1) % options.snapshot_every == 0 ? UpdateKind::snapshot
                : (sequence % 2 == 0 ? UpdateKind::bid : UpdateKind::ask);
        }
        if (options.inject_gap && index == options.gap_at) {
            if (options.snapshot_every != 0) {
                // Omit one packet so healthy and recovered streams share the same suffix.
                continue;
            }
            ++sequences[symbol];
            sequence = sequences[symbol];
        }
        const auto frame = make_frame(
            symbol, sequence, kind, options.inject_invalid && index == options.invalid_at);

        const std::uint64_t capture_ns = index * 10000ULL;
        const auto seconds = static_cast<std::uint32_t>(1700000000ULL + capture_ns / 1000000000ULL);
        const auto micros = static_cast<std::uint32_t>((capture_ns % 1000000000ULL) / 1000ULL);
        write_u32(output, seconds);
        write_u32(output, micros);
        write_u32(output, static_cast<std::uint32_t>(frame.size()));
        write_u32(output, static_cast<std::uint32_t>(frame.size()));
        output.write(reinterpret_cast<const char*>(frame.data()),
                     static_cast<std::streamsize>(frame.size()));
        if (!output) {
            throw std::runtime_error("failed while writing capture file");
        }
    }
}

}  // namespace marketlab
