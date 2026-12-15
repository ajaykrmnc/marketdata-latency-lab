#include "marketlab/pipeline.hpp"

#include <atomic>
#include <chrono>
#include <exception>
#include <thread>

#include "marketlab/book.hpp"
#include "marketlab/decoder.hpp"
#include "marketlab/pcap.hpp"
#include "marketlab/spsc_ring.hpp"
#include "marketlab/types.hpp"

namespace marketlab {

ReplaySummary replay_capture(const std::string& path, ReplayOptions options) {
    ReplaySummary summary;
    const auto started = Clock::now();
    SpscRing<QueuedUpdate, kQueueCapacity> queue;
    TopOfBookView book;
    std::atomic<bool> producer_done{false};

    std::thread consumer([&] {
        for (;;) {
            QueuedUpdate queued;
            if (!queue.try_pop(queued)) {
                if (!producer_done.load(std::memory_order_acquire)) {
                    std::this_thread::yield();
                    continue;
                }
                // Recheck after observing producer completion so the acquire
                // synchronizes with every enqueue performed before shutdown.
                if (!queue.try_pop(queued)) {
                    break;
                }
            }

            const auto dequeued_at = Clock::now();
            const auto queue_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                dequeued_at - queued.enqueued_at).count();
            summary.queue_residence.record(static_cast<std::uint64_t>(queue_ns));

            const auto apply_started = Clock::now();
            const auto result = book.apply(queued.update);
            const auto applied_at = Clock::now();
            const auto apply_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                applied_at - apply_started).count();
            summary.apply_time.record(static_cast<std::uint64_t>(apply_ns));
            ++summary.processed;

            switch (result) {
                case ApplyResult::applied:
                    break;
                case ApplyResult::sequence_gap:
                    ++summary.sequence_gaps;
                    break;
                case ApplyResult::gap_requires_snapshot:
                    ++summary.sequence_gaps;
                    ++summary.deltas_blocked;
                    break;
                case ApplyResult::awaiting_snapshot:
                    ++summary.deltas_blocked;
                    break;
                case ApplyResult::snapshot_applied:
                    ++summary.snapshots_applied;
                    break;
                case ApplyResult::snapshot_after_gap:
                    ++summary.sequence_gaps;
                    ++summary.snapshots_applied;
                    break;
                case ApplyResult::snapshot_recovered:
                    ++summary.snapshots_applied;
                    ++summary.books_recovered;
                    break;
                case ApplyResult::duplicate_or_reordered:
                    ++summary.duplicate_or_reordered;
                    break;
                case ApplyResult::invalid:
                    ++summary.invalid_updates;
                    break;
            }
            if (options.stall_every != 0 && summary.processed % options.stall_every == 0) {
                std::this_thread::sleep_for(std::chrono::microseconds(options.stall_us));
            }
        }
    });

    std::exception_ptr producer_error;
    try {
        PcapReader capture(path);
        CapturePacket packet;
        while (capture.next(packet)) {
            ++summary.packets;
            const auto decoded = decode_packet(packet);
            if (decoded.status == DecodeStatus::ignored_protocol) {
                ++summary.ignored_protocol;
                continue;
            }
            if (decoded.status == DecodeStatus::ignored_port) {
                ++summary.ignored_port;
                continue;
            }
            if (decoded.status == DecodeStatus::malformed) {
                ++summary.malformed;
                continue;
            }

            ++summary.decoded;
            QueuedUpdate queued{decoded.update, Clock::now()};
            for (;;) {
                queued.enqueued_at = Clock::now();
                if (queue.try_push(queued)) {
                    break;
                }
                if (options.overflow == OverflowMode::drop_new) {
                    ++summary.dropped;
                    break;
                }
                ++summary.producer_backpressure;
                std::this_thread::yield();
            }
        }
    } catch (...) {
        producer_error = std::current_exception();
    }

    producer_done.store(true, std::memory_order_release);
    consumer.join();
    if (producer_error) {
        std::rethrow_exception(producer_error);
    }

    const auto finished = Clock::now();
    summary.elapsed_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(finished - started).count());
    summary.active_symbols = book.active_symbols();
    summary.stale_symbols = book.stale_symbols();
    summary.book_checksum = book.checksum();
    return summary;
}

}  // namespace marketlab
