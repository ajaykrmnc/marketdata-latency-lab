# Benchmarking and Latency Interpretation

## What is measured

The replay reports two host-side intervals:

- Queue residence: from the producer timestamp immediately before a successful enqueue to the consumer timestamp after dequeue.
- Book apply time: time around validation and assignment in the fixed per-symbol top-of-book array.

It also reports processed updates divided by total replay wall time. That throughput includes PCAP reads, Ethernet/IP/UDP parsing, queue handoff, scheduling, and book updates.

These are software measurements within one process. They do not measure NIC receive latency, kernel-to-userspace latency, exchange dissemination, clock synchronization error, network propagation, trading decision time, or order execution.

## Clock domains

The implementation uses std::chrono::steady_clock for intervals because it is monotonic within the process. It retains PCAP packet time separately. Subtracting the PCAP timestamp from steady_clock would be invalid unless the clocks had a defined mapping and synchronization uncertainty.

Linux can provide software and hardware packet timestamping through socket interfaces. Hardware timestamps are generated at a NIC or driver boundary and have their own clock source and calibration requirements. A serious latency study must define the timestamp locations, clock domain, synchronization method, and uncertainty before comparing values.

## Histogram accuracy

The project uses a fixed 64-bucket logarithmic histogram. A recorded value is placed in a bucket based on its most significant bit. Reported percentile values are the upper bound of the bucket that contains the percentile rank, not exact quantiles. This gives bounded memory and constant-time recording while making the approximation explicit.

The maximum is stored as an exact observed value. Very high percentile estimates can be coarse because each bucket covers a power-of-two interval. A production benchmark might use HDR Histogram or a carefully calibrated histogram with configurable precision and coordinated-omission handling.

## Reproducible comparisons

For a fair comparison:

1. Build Release with the same compiler and flags.
2. Use the same capture file and event count.
3. Run on the same host, power mode, and operating-system version.
4. Report warm-up and repeat count; publish the distribution across runs.
5. Record queue mode, symbol count, snapshot interval, dropped events, and sequence gaps.
6. Avoid concurrent workloads and state whether CPU affinity or isolation was used.
7. Include compiler version and the exact command in benchmark output or notes.

The replay does not pin threads, control CPU frequency, bind memory to a NUMA node, or isolate interrupts. Those are intentional next-step experiments. Adding them without measuring the target environment can make results less portable and more difficult to interpret.

## Backpressure versus drop-new

Backpressure mode retries when the ring is full. It preserves decoded updates but increases the producer's waiting and may affect replay throughput. The counter records full observations, not the number of unique events that encountered a full ring.

Drop-new mode makes the producer continue and discards an update only when the ring is full. That can create a feed sequence gap. The summary reports both drops and gaps so the downstream effect is visible.

Neither policy is universally correct. A live feed handler must consider protocol guarantees, queue ownership, ability to request a snapshot, and whether blocking the receive path creates additional loss upstream.

## Result interpretation

A low queue residence result can coincide with substantial loss. Read latency together with processed count, drop count, sequence gaps, blocked deltas, recoveries, remaining stale symbols, and the final book checksum. Queue residence starts at the successful enqueue attempt. It excludes time the producer spends waiting to push a message.

Do not compare a laptop synthetic replay number to a venue's published latency figure. The workload, timestamp point, hardware, load, and statistical method would differ.
