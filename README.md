# Market Data Latency Lab

A C++20 market data replay engine that decodes Ethernet/IPv4/UDP captures, passes updates through a bounded SPSC ring, and reconstructs a per-symbol top of book. Incremental replay detects sequence gaps, suppresses updates to stale symbols, and resumes from sequenced snapshots. The benchmark reports software latency tails, queue drops, and recovery outcomes.

This is a systems and measurement lab, not a trading strategy or exchange simulator. It uses synthetic data and an explicitly documented feed format. It does not claim NIC-to-application, exchange-to-application, or production HFT latency.

## Why this project

The project brings together networking and performance concerns that appear in market-data infrastructure:

- parse captured Ethernet, IPv4, and UDP frames safely;
- validate an application-level feed message and per-symbol sequence;
- hand events across threads through a fixed-capacity SPSC ring;
- define what happens when the queue fills;
- measure tail latency with a bounded histogram;
- show whether the final book view is deterministic through a checksum.

The implementation is dependency-free C++20 so the parser and queue can be built on macOS or Linux. The input format is classic PCAP with Ethernet link type and a synthetic MDF1 feed message on UDP destination port 9000.

## Build

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
~~~

A debug build is also useful for iteration:

~~~sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
~~~

AddressSanitizer or ThreadSanitizer can be enabled where supported:

~~~sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DMARKETLAB_ENABLE_ASAN=ON
cmake --build build-asan --parallel
~~~

## Generate and replay a capture

Create one million deterministic packets with 32 symbols:

~~~sh
./build/marketdata-lab generate build/demo.pcap --events 1000000 --symbols 32
./build/marketdata-lab replay build/demo.pcap
~~~

Inject a sequence gap at zero-based event 500 and one crossed-book update at event 800:

~~~sh
./build/marketdata-lab generate build/edge-cases.pcap --events 10000 --symbols 8 --gap-at 500 --invalid-at 800
./build/marketdata-lab replay build/edge-cases.pcap --json
~~~

Use drop-new mode to observe what happens when a producer refuses to wait for ring capacity:

~~~sh
./build/marketdata-lab replay build/demo.pcap --overflow drop
~~~

The default backpressure mode preserves decoded messages by yielding until the consumer frees a slot. Drop-new mode discards an event only when the ring is full. A later sequence jump can expose the loss. Queue drops are counted even when the capture ends before another update arrives.

## Reproduce recovery and queue overload

Generate clean and lossy versions of the same incremental workload. Each symbol starts with a snapshot and gets another every 64 sequence values. The lossy capture omits packet 500.

~~~sh
./build/marketdata-lab generate build/clean.pcap --events 200000 --symbols 32 --snapshot-every 64
./build/marketdata-lab generate build/loss.pcap --events 200000 --symbols 32 --snapshot-every 64 --gap-at 500
./build/marketdata-lab replay build/clean.pcap --json
./build/marketdata-lab replay build/loss.pcap --json
~~~

The lossy stream should show one detected gap, 48 blocked deltas, one recovery, and the same final checksum as the clean stream. A capture that ends before recovery reports the affected symbol as stale and excludes it from the active book checksum.

Hold the consumer for 2 ms every 2,048 processed events and compare both queue policies on the same input:

~~~sh
for mode in backpressure drop; do
  ./build/marketdata-lab replay build/clean.pcap --overflow "$mode" --stall-every 2048 --stall-us 2000 --json
done
ctest --test-dir build --output-on-failure
~~~

Read p99 and p99.9 queue residence alongside drops, recoveries, and remaining stale symbols. The stall is a requested software sleep and actual duration depends on the scheduler. [Recorded replay and overload results](docs/results.md) include the workload and measured tradeoff.

## Measurement contract

The queue-residence clock starts immediately before a successful enqueue attempt and stops when the consumer dequeues the item. Apply time surrounds only the top-of-book validation and update. Both use one process's std::chrono::steady_clock.

The PCAP timestamp is retained as event metadata and is never subtracted from the host monotonic clock. The synthetic timestamp and host clock do not share a guaranteed clock domain. Results are therefore software pipeline measurements, not packet wire latency.

Percentiles are approximate upper bounds from a 64-bucket logarithmic histogram. Replay throughput includes file reading, decoding, queue handoff, and book updates. The exact figures depend on the host, compiler, build mode, scheduling, and capture size. Compare runs on the same machine under the same conditions; do not present a laptop result as an exchange or NIC benchmark.

## Format and implementation details

- [Architecture](docs/architecture.md) describes the pipeline and concurrency contract.
- [Wire format](docs/wire-format.md) specifies PCAP support and the synthetic MDF1 message.
- [Benchmarking](docs/benchmarking.md) explains clocks, histograms, throughput, and fair comparisons.
- [Roadmap](docs/roadmap.md) lists production-oriented extensions and prerequisites.
- [Interview walkthrough](docs/interview-walkthrough.md) gives a truthful demo script and discussion prompts.
- [References](docs/references.md) links to Linux kernel and DPDK primary documentation.

The incremental feed replaces one side of the top of book at a time. A forward gap makes that symbol stale. While stale, deltas advance the observed sequence watermark without changing the quote. An explicit snapshot at or above the watermark installs both sides. Legacy absolute-only captures still accept a later complete quote after a gap.

## Deliberate limits

This version reads classic PCAP only, Ethernet link type only, IPv4/UDP only, and one synthetic feed schema. It allows up to two VLAN tags. It does not parse PCAPNG, IPv6, IP fragments, exchange-native binary protocols, or validate IP/UDP checksums. No live socket or NIC is opened.

The project demonstrates a bounded SPSC handoff, not DPDK or AF_XDP. The queue copies a fixed-size event into preallocated storage. The PCAP reader and protocol decoder are user-space software. A future Linux adapter can be introduced behind the capture-source boundary after queue ownership, buffer lifetime, and timestamp semantics are specified.

## License

MIT. See [LICENSE](LICENSE).
