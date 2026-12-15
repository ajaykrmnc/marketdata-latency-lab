# Capture and Feed Wire Format

## Classic PCAP container

The reader accepts classic PCAP version 2.4 with Ethernet link type 1. It recognizes little- or big-endian captures and microsecond or nanosecond timestamp magic values. Captured packet length must fit within both the declared snap length and the fixed reader buffer; the packet body must be complete.

PCAPNG is not supported. Nor are Linux cooked capture, raw IP, loopback, or other link types. A capture written by a tool must be saved as Ethernet PCAP for this decoder.

For each packet, the recorded timestamp is converted to nanoseconds and carried with the decoded event. It is not a latency clock. Classic PCAP timestamps can have different origins and synchronization quality from the host's steady clock.

## Link and transport stack

The decoder supports Ethernet II, zero to two 802.1Q or 802.1ad VLAN headers, IPv4 with variable header length, unfragmented UDP, and UDP destination port 9000.

It does not validate IPv4 header checksums or UDP checksums. The generator writes a valid IPv4 header checksum and uses zero for the optional IPv4 UDP checksum. It does not support IPv6 or fragments, because fragment reassembly would require buffering and timeout semantics outside this lab's scope.

Bounds are checked before every field read. IP total length must include the IPv4 header and UDP header, fit within the captured frame, and contain the declared UDP length. Ethernet padding beyond the IP packet is ignored.

## MDF1 application message

All MDF1 fields use network byte order (big-endian). The message is exactly 44 bytes:

| Offset | Width | Field | Meaning |
| --- | ---: | --- | --- |
| 0 | 4 | Magic | ASCII MDF1 |
| 4 | 1 | Version | 1 |
| 5 | 1 | Message type | 1 absolute quote, 2 bid replacement, 3 ask replacement, 4 snapshot |
| 6 | 2 | Flags | Must be zero |
| 8 | 8 | Sequence | Nonzero per-symbol monotonically increasing sequence |
| 16 | 4 | Symbol ID | Unsigned integer from 0 through 1023 |
| 20 | 8 | Bid price ticks | Positive integer price in instrument ticks |
| 28 | 8 | Ask price ticks | Positive integer price in instrument ticks |
| 36 | 4 | Bid size | Positive displayed quantity |
| 40 | 4 | Ask size | Positive displayed quantity |

A bid or ask replacement carries a positive price and size only for its own side. The unused side must encode zeros. Full quotes and snapshots carry both sides. The combined quote is rejected if its bid exceeds its ask. A locked quote is allowed.

MDF1 sequences are per symbol. A forward gap on a delta invalidates that symbol. While stale, later deltas only advance the watermark. A valid snapshot at or above the watermark can restore the symbol. Older snapshots and repeated updates on a healthy book are ignored. A legacy absolute message carries complete state and remains directly applicable across a gap.

## Generator behavior

The generator creates a little-endian classic PCAP with Ethernet/IPv4/UDP frames and one MDF1 message per packet. It interleaves symbols in a deterministic round-robin order. Each symbol has its own sequence counter.

The optional zero-based gap index skips one sequence value in legacy mode. With a snapshot interval, the generator starts each symbol with a snapshot and emits alternating bid and ask replacements between snapshots. In that mode the gap index omits the packet and leaves all subsequent sequence numbers and quotes unchanged. A gap index in the first symbol round is rejected. The invalid index produces a crossing quote or side replacement.

The capture timestamp advances in synthetic increments. It is useful for checking PCAP parsing, but it should not be interpreted as synchronized exchange time.
