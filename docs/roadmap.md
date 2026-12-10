# Engineering Roadmap

The current implementation intentionally stops at offline replay and a small bounded pipeline. This roadmap describes what would be needed to move toward production infrastructure, in order from correctness groundwork to hardware integration.

## 1. Broaden packet and protocol coverage

Add PCAPNG, IPv6, robust VLAN stacks, and protocol-specific parsers behind explicit interfaces. Add capture fixtures from a documented public protocol or a generated exchange-native subset. Define checksum policy and precise malformed-packet categories.

For incremental order-book feeds, add snapshot recovery. Track book validity per symbol; after a sequence gap, stop publishing that symbol's state until a trusted snapshot and replay sequence restore continuity. Absolute top-of-book updates in MDF1 do not model this recovery problem.

## 2. Strengthen metrics and benchmark method

Replace logarithmic bucket bounds with a histogram designed for the target percentile range. Add warm-up, repeated trials, output metadata, confidence ranges, CPU affinity experiments, and queue occupancy/high-water statistics. Separate file decode throughput from queue/book throughput so each stage can be analyzed independently.

Use hardware timestamping only with an explicit clock-domain model. Record whether timestamps are hardware or software, the NIC/driver, PTP state, synchronization offset, and uncertainty. Never label a software timestamp as wire latency.

## 3. Introduce a real capture source

On Linux, AF_XDP exposes UMEM frames and RX/TX rings to userspace. These rings have single-producer/single-consumer ownership constraints, and zero-copy availability depends on the driver and bind mode. An adapter should make copy versus zero-copy mode observable and fail when a requested mode is unavailable.

DPDK provides fixed-capacity rings with single- or multi-producer and consumer modes. A future DPDK adapter would need explicit core affinity, hugepage/memory setup, NIC queue ownership, packet buffer lifecycle, and deployment prerequisites.

Keep the capture-source interface separate from the market-data decoder and book projection. Do not claim zero-copy when the code still copies packet bytes or event structures.

## 4. Add production operating controls

A service receiving live feed traffic needs configuration for interface, queue, filter, CPU core, memory allocation, overflow policy, and recovery behavior. It also needs process health, queue pressure alerts, feed gap alarms, shutdown/drain semantics, and safe restart or snapshot recovery.

All thresholds need workload-specific measurement. A generic default can demonstrate the mechanism but cannot serve as a venue or production recommendation.

## 5. Keep decision and trading layers out of scope

This project is an infrastructure pipeline. It does not produce trade signals, route orders, or claim profitability. If a later project adds order entry, that introduces a different risk and control surface: venue protocol state, throttles, cancel/replace semantics, kill switches, risk checks, and authorization.

## Project invariants for future changes

- Never silently lose a feed update; count and expose every drop.
- Do not mutate a book after a stale, duplicate, or invalid update.
- On delta-feed gaps, mark state invalid until recovery completes.
- Keep each ring's producer and consumer ownership explicit.
- Keep network and exchange timestamps separate from local monotonic intervals.
- Publish benchmark methodology next to the result.
