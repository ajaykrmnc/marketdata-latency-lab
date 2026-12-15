# Architecture

## Processing path

~~~text
Classic PCAP file
   │
   ▼
PcapReader
  - global header and packet bounds
  - capture timestamp retained as metadata
   │
   ▼
Frame decoder
  Ethernet → optional VLAN → IPv4 → UDP/9000 → MDF1
   │
   ▼
SPSC ring, capacity 4096
   │
   ▼
Consumer
  sequence validation → top-of-book update or snapshot recovery → latency histograms
   │
   ▼
Text or JSON summary
~~~

The replay command runs one producer on the calling thread and one consumer thread. The producer reads and decodes frames. The consumer updates a fixed array of per-symbol quotes. The communication boundary is a bounded queue of fixed-size values.

## SPSC ring contract

SPSC means single producer, single consumer. Only one thread may call try_push and only one other thread may call try_pop. This restriction makes the queue substantially simpler than a general MPMC queue. The type and capacity are fixed at compile time, and capacity must be a power of two.

The queue keeps monotonically increasing producer and consumer indexes. The array slot is chosen with index AND (capacity minus one). The producer checks the consumer index with acquire ordering, writes the slot, then publishes the new producer index with release ordering. The consumer acquires the producer index before reading the slot, then releases the updated consumer index so the producer may reuse that slot.

Release/acquire ordering publishes slot contents without a mutex. Relaxed ordering is used for the index owned by the calling side because that side is the only writer. The cursor wrappers are aligned to 64 bytes to reduce cache-line sharing on common CPUs; cache-line size is architecture-specific, so this is a tuning assumption rather than a universal hardware guarantee.

When the queue is full, backpressure mode yields and retries. This avoids silent loss but consumes producer time and can increase latency. Drop-new mode discards that decoded update and increments a counter. The two modes expose a key feed-handler tradeoff: preserve every update by slowing intake, or preserve intake pace while making loss explicit and recovering state.

## Parsing boundary

The PCAP reader owns one reusable packet buffer. A returned packet view is valid only until the next call to next, so decode_packet immediately converts the bytes into a small MarketUpdate value before the reader overwrites the buffer.

The decoder validates frame bounds before reading fields. It never casts an unaligned byte address to a packed C++ structure. Instead it reads network-order integers byte by byte. This avoids undefined behavior from alignment and host endianness assumptions.

The decoder treats unsupported protocols and UDP ports as ignored traffic. Truncated structures, fragments, invalid lengths, wrong message magic/version, and out-of-range symbols are malformed. Book-level values such as crossed prices are rejected by TopOfBookView after decoding.

## Per-symbol state and sequence handling

TopOfBookView uses a fixed 1024-slot array. A symbol slot stores its last accepted sequence, bid/ask prices in integer ticks, sizes, and initialization state. There is no map lookup or allocation for each update.

Each symbol has its own sequence watermark and validity state. A complete quote establishes the baseline. Contiguous incremental messages replace one side. A forward gap marks that symbol stale and suppresses subsequent deltas, which still advance its observed watermark. An invalid contiguous delta also marks its symbol stale.

A valid snapshot at or above a stale symbol's watermark restores both sides. A healthy symbol rejects repeated or older sequence values. The active symbol count and checksum exclude stale quotes. Legacy absolute quotes continue to apply across a gap because each contains complete state. A drop at the end of a capture may have no later sequence to reveal its affected symbol, so the overall queue drop counter matters even when the active symbol count appears healthy.

## Thread ownership and counters

The producer owns counters for packets read, decode outcomes, drops, and full-queue retries. The consumer owns counters for applied updates, gaps, duplicate/reordered events, invalid quotes, and latency histograms. The main thread reads the summary only after the consumer joins, so counters do not need cross-thread atomics.

The producer publishes completion with a release store. The consumer observes it with an acquire load and exits only after the ring is empty. If file processing throws, the producer captures the exception, signals completion, drains and joins the consumer, then rethrows on the main thread. That avoids destroying a joinable thread during error handling.

## Error model

Malformed packets are counted and skipped so one bad frame does not prevent the rest of a capture from being analyzed. Invalid PCAP structure is a capture-level error and aborts replay, because continuing after a truncated record boundary would make all following offsets untrustworthy. An unreadable file is also a command error.

An unsupported EtherType, protocol, or destination port is counted separately from malformed data. These are valid packets outside the application's selected feed, not necessarily corrupt packets.

## Complexity and allocation behavior

The hot path uses fixed-size event objects, a preallocated ring, a fixed per-symbol quote array, and fixed histogram buckets. The file stream and standard-library thread runtime still have their own buffering and operating-system behavior, so the project does not claim a fully allocation-free process.

The top-of-book update is O(1) per message. Packet parsing is O(frame length) with a fixed upper bound from the capture buffer. Final active-symbol count and checksum are O(1024), performed once after replay.
