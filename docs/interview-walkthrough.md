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

Then create a feed gap and a crossed quote:

~~~sh
./build/marketdata-lab generate build/edge.pcap --events 10000 --symbols 8 --gap-at 500 --invalid-at 800
./build/marketdata-lab replay build/edge.pcap
~~~

The counters demonstrate that a gap can be accepted when the message contains a complete absolute top-of-book state, while a crossed quote is rejected. This behavior would be different for an incremental depth feed, which must recover from a trusted snapshot after a gap.

Compare backpressure and drop-new modes on the same capture. Use the gap and drop counters to explain why lower queueing time alone is not a correctness result.

## Engineering decisions worth discussing

### Why SPSC

The pipeline has one capture reader and one book consumer, so the queue contract can be single-producer/single-consumer. That avoids pretending a general multi-producer queue is required. If the capture stage later has multiple NIC queues, use one SPSC ring per queue or select a multi-producer design after measuring contention and preserving per-feed ordering.

### Why a fixed-capacity queue

A fixed bound makes memory use predictable and forces an explicit full-queue policy. Backpressure preserves data by slowing replay. Drop-new keeps the producer moving while accounting for loss. A real receiver must assess whether blocking the receive path moves the loss upstream and whether protocol recovery is available.

### Why absolute top-of-book records

An absolute quote allows a later valid update to restore the latest displayed state after a missing sequence. An incremental order-by-order message does not; omitted deltas make the reconstructed book incorrect until a snapshot or replay repair succeeds. MDF1 chooses the simpler behavior to keep this lab focused on capture, queueing, and measurement.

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
