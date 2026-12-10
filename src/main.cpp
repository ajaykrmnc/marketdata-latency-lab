#include <charconv>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

#include "marketlab/generator.hpp"
#include "marketlab/metrics.hpp"
#include "marketlab/pipeline.hpp"

namespace {

void usage(std::ostream& out) {
    out << "Market Data Latency Lab\n"
        << "  marketdata-lab generate <capture.pcap> [--events N] [--symbols N]"
           " [--gap-at INDEX] [--invalid-at INDEX]\n"
        << "  marketdata-lab replay <capture.pcap> [--overflow backpressure|drop] [--json]\n";
}

std::uint64_t parse_u64(std::string_view value, std::string_view option) {
    std::uint64_t parsed{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size()) {
        throw std::invalid_argument("invalid integer for " + std::string(option));
    }
    return parsed;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2 || std::string_view(argv[1]) == "--help"
            || std::string_view(argv[1]) == "-h") {
            usage(std::cout);
            return argc < 2 ? 2 : 0;
        }

        const std::string command = argv[1];
        if (command != "generate" && command != "replay") {
            usage(std::cerr);
            return 2;
        }
        if (argc < 3) {
            throw std::invalid_argument("a capture path is required");
        }
        const std::string path = argv[2];

        if (command == "generate") {
            marketlab::GeneratorOptions options;
            for (int i = 3; i < argc; ++i) {
                const std::string_view flag = argv[i];
                if ((flag != "--events" && flag != "--symbols"
                     && flag != "--gap-at" && flag != "--invalid-at")
                    || i + 1 >= argc) {
                    throw std::invalid_argument("unknown option or missing value: " + std::string(flag));
                }
                const auto value = std::string_view(argv[++i]);
                if (flag == "--events") {
                    options.events = parse_u64(value, flag);
                } else if (flag == "--symbols") {
                    const auto parsed = parse_u64(value, flag);
                    if (parsed > UINT32_MAX) {
                        throw std::invalid_argument("--symbols is out of range");
                    }
                    options.symbols = static_cast<std::uint32_t>(parsed);
                } else if (flag == "--gap-at") {
                    options.inject_gap = true;
                    options.gap_at = parse_u64(value, flag);
                } else {
                    options.inject_invalid = true;
                    options.invalid_at = parse_u64(value, flag);
                }
            }
            marketlab::generate_capture(path, options);
            std::cout << "Generated " << options.events << " events across "
                      << options.symbols << " symbols in " << path << '\n';
            return 0;
        }

        marketlab::ReplayOptions options;
        bool json = false;
        for (int i = 3; i < argc; ++i) {
            const std::string_view flag = argv[i];
            if (flag == "--json") {
                json = true;
                continue;
            }
            if (flag == "--overflow" && i + 1 < argc) {
                const std::string_view value = argv[++i];
                if (value == "backpressure") {
                    options.overflow = marketlab::OverflowMode::backpressure;
                } else if (value == "drop") {
                    options.overflow = marketlab::OverflowMode::drop_new;
                } else {
                    throw std::invalid_argument("overflow must be backpressure or drop");
                }
                continue;
            }
            throw std::invalid_argument("unknown or incomplete replay option: " + std::string(flag));
        }

        const auto summary = marketlab::replay_capture(path, options);
        std::cout << marketlab::format_summary(summary, json);
        return summary.malformed == 0 && summary.invalid_updates == 0 ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
