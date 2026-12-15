#include "marketlab/metrics.hpp"

#include <bit>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace marketlab {

void LogHistogram::record(std::uint64_t nanoseconds) noexcept {
    const auto width = std::bit_width(nanoseconds);
    const auto index = width > 0 ? static_cast<std::size_t>(width - 1) : 0;
    ++buckets_[index];
    ++count_;
    if (nanoseconds > maximum_) {
        maximum_ = nanoseconds;
    }
}

std::uint64_t LogHistogram::percentile_upper_bound(double percentile) const noexcept {
    if (count_ == 0) {
        return 0;
    }
    const auto target = static_cast<std::uint64_t>(
        std::ceil(percentile * static_cast<double>(count_)));
    std::uint64_t cumulative = 0;
    for (std::size_t i = 0; i < buckets_.size(); ++i) {
        cumulative += buckets_[i];
        if (cumulative >= target) {
            if (i == 63) {
                return maximum_;
            }
            return (std::uint64_t{1} << (i + 1)) - 1;
        }
    }
    return maximum_;
}

std::string format_summary(const ReplaySummary& s, bool json) {
    const double seconds = static_cast<double>(s.elapsed_ns) / 1'000'000'000.0;
    const double rate = seconds > 0.0 ? static_cast<double>(s.processed) / seconds : 0.0;

    if (json) {
        std::ostringstream out;
        out << std::fixed << std::setprecision(2)
            << "{\n"
            << "  \"packets\": " << s.packets << ",\n"
            << "  \"decoded\": " << s.decoded << ",\n"
            << "  \"processed\": " << s.processed << ",\n"
            << "  \"ignored_protocol\": " << s.ignored_protocol << ",\n"
            << "  \"ignored_port\": " << s.ignored_port << ",\n"
            << "  \"malformed\": " << s.malformed << ",\n"
            << "  \"sequence_gaps\": " << s.sequence_gaps << ",\n"
            << "  \"deltas_blocked\": " << s.deltas_blocked << ",\n"
            << "  \"snapshots_applied\": " << s.snapshots_applied << ",\n"
            << "  \"books_recovered\": " << s.books_recovered << ",\n"
            << "  \"duplicate_or_reordered\": " << s.duplicate_or_reordered << ",\n"
            << "  \"invalid_updates\": " << s.invalid_updates << ",\n"
            << "  \"dropped\": " << s.dropped << ",\n"
            << "  \"producer_backpressure\": " << s.producer_backpressure << ",\n"
            << "  \"active_symbols\": " << s.active_symbols << ",\n"
            << "  \"stale_symbols\": " << s.stale_symbols << ",\n"
            << "  \"elapsed_ns\": " << s.elapsed_ns << ",\n"
            << "  \"events_per_second\": " << rate << ",\n"
            << "  \"queue_residence_ns\": {\"p50_upper\": "
            << s.queue_residence.percentile_upper_bound(0.50)
            << ", \"p99_upper\": " << s.queue_residence.percentile_upper_bound(0.99)
            << ", \"p999_upper\": " << s.queue_residence.percentile_upper_bound(0.999)
            << ", \"max\": " << s.queue_residence.maximum() << "},\n"
            << "  \"apply_time_ns\": {\"p50_upper\": "
            << s.apply_time.percentile_upper_bound(0.50)
            << ", \"p99_upper\": " << s.apply_time.percentile_upper_bound(0.99)
            << ", \"p999_upper\": " << s.apply_time.percentile_upper_bound(0.999)
            << ", \"max\": " << s.apply_time.maximum() << "},\n"
            << "  \"book_checksum\": " << s.book_checksum << "\n"
            << "}\n";
        return out.str();
    }

    std::ostringstream out;
    out << std::fixed << std::setprecision(2)
        << "Capture replay summary\n"
        << "  packets read:             " << s.packets << '\n'
        << "  feed messages decoded:    " << s.decoded << '\n'
        << "  updates processed:        " << s.processed << '\n'
        << "  non-IPv4/UDP ignored:     " << s.ignored_protocol << '\n'
        << "  other UDP ports ignored:  " << s.ignored_port << '\n'
        << "  malformed packets:        " << s.malformed << '\n'
        << "  sequence gaps:            " << s.sequence_gaps << '\n'
        << "  deltas blocked:           " << s.deltas_blocked << '\n'
        << "  full snapshots applied:   " << s.snapshots_applied << '\n'
        << "  book recoveries:          " << s.books_recovered << '\n'
        << "  duplicate/reordered:      " << s.duplicate_or_reordered << '\n'
        << "  invalid book updates:     " << s.invalid_updates << '\n'
        << "  queue drops:              " << s.dropped << '\n'
        << "  producer backpressure:    " << s.producer_backpressure << '\n'
        << "  active symbols:           " << s.active_symbols << '\n'
        << "  stale symbols:            " << s.stale_symbols << '\n'
        << "  replay elapsed:           " << seconds << " s\n"
        << "  processed rate:           " << rate << " events/s\n"
        << "  queue residence ns:       p50<=" << s.queue_residence.percentile_upper_bound(0.50)
        << " p99<=" << s.queue_residence.percentile_upper_bound(0.99)
        << " p99.9<=" << s.queue_residence.percentile_upper_bound(0.999)
        << " max=" << s.queue_residence.maximum() << '\n'
        << "  book apply ns:            p50<=" << s.apply_time.percentile_upper_bound(0.50)
        << " p99<=" << s.apply_time.percentile_upper_bound(0.99)
        << " p99.9<=" << s.apply_time.percentile_upper_bound(0.999)
        << " max=" << s.apply_time.maximum() << '\n'
        << "  final book checksum:      " << s.book_checksum << '\n';
    return out.str();
}

}  // namespace marketlab
