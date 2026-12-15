# Interview Walkthrough

## One-minute project description

“I built a C++20 market-data replay lab focused on infrastructure correctness and measurement. It reads Ethernet PCAP frames, validates IPv4/UDP and a documented synthetic feed message, then passes fixed-size updates across a bounded SPSC queue to a consumer that maintains per-symbol top-of-book state. The replay tracks sequence gaps, invalid quotes, drops, queue residence, and apply time. I made the timestamp contract explicit: these are host-side software measurements, not NIC or exchange latency.”

This description is deliberately specific. It states what is implemented, what correctness conditions are visible, and what the performance numbers do not mean.

## Short demonstration

Build the executable, generate a deterministic capture, and replay it:

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/marketdata-lab generate build/normal.pcap --events 100000 --symbols 16
./build/marketdata-lab replay build/normal.pcap --json
~~~

Show the processed count, active symbols, sequence-gap count, drop count, queue residence distribution, apply distribution, and book checksum. Explain that the histogram reports logarithmic bucket upper bounds.

Then omit an incremental packet and wait for a snapshot:

~~~sh
./build/marketdata-lab generate build/edge.pcap --events 200000 --symbols 32 --snapshot-every 64 --gap-at 500
./build/marketdata-lab replay build/edge.pcap --json
~~~

Explain why the affected symbol suppresses deltas until a snapshot reaches the latest observed sequence. The clean and lossy versions converge to the same final checksum. Cutting the lossy capture short leaves one stale symbol and excludes it from the checksum.

Compare backpressure and drop-new under the same consumer stall. Explain how two runs can show similar processing rates and percentile bounds even though they process very different numbers of updates. [Recorded results](results.md)

## Engineering decisions worth discussing

### Why SPSC

The pipeline has one capture reader and one book consumer, so the queue contract can be single-producer/single-consumer. That avoids pretending a general multi-producer queue is required. If the capture stage later has multiple NIC queues, use one SPSC ring per queue or select a multi-producer design after measuring contention and preserving per-feed ordering.

### Why a fixed-capacity queue

A fixed bound makes memory use predictable and forces an explicit full-queue policy. Backpressure preserves data by slowing replay. Drop-new keeps the producer moving while accounting for loss. A real receiver must assess whether blocking the receive path moves the loss upstream and whether protocol recovery is available.

### Why distinguish snapshots and deltas

A full update replaces both sides at once. A delta may change only the bid or ask, so missing a previous update can leave the other side stale. MDF1 prevents a stale quote from counting as active while waiting for a snapshot. A live exchange adapter would need venue-specific recovery and an explicit policy for buffering updates during snapshot retrieval.

### Why no DPDK or AF_XDP dependency

A portable offline replay keeps the data path buildable on the developer's current machine and makes parser and queue behavior inspectable. A Linux capture adapter is a separate boundary with kernel, driver, NIC queue, UMEM or mbuf lifecycle, privilege, and zero-copy negotiation requirements. The roadmap names those prerequisites without claiming that the current code already has them.

### Why no “ultra-low-latency” result

The result includes file I/O, software parsing, thread scheduling, and local queueing. It does not use NIC hardware timestamps, CPU pinning, NUMA binding, or production traffic. The project demonstrates a measurement method and systems decisions; a benchmark claim requires a controlled target platform and documented measurement points.

## Questions to prepare for

- What happens if the ring fills? How does each overflow policy affect feed integrity?
- Which memory order pairs publish queue slots, and what invariant does each release/acquire establish?
- Why are the queue cursors separated onto different cache lines? What assumption is hidden in the 64-byte alignment?
- How do you distinguish a sequence gap from a duplicate or reordered event?
- Why can an absolute quote recover after a gap while a delta book cannot?
- Which timestamp does the p99 describe? What clocks are involved?
- How would you add hardware receive timestamps and verify that the selected NIC actually provides them?
- How would you partition feeds across CPU cores while preserving per-symbol order?
- What would happen on consumer stall, process restart, malformed packet, or short PCAP record?
- Which measurements would you collect before replacing the local queue with DPDK or AF_XDP?

## Honest scope

Do not describe MDF1 as an exchange protocol, the SPSC queue as DPDK, the offline parser as a live feed handler, or queue residence as market-data network latency. The project is a clear foundation for those extensions and a concrete way to discuss packet parsing, ownership, backpressure, sequence integrity, and measurement discipline.
