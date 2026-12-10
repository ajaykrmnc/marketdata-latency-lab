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
| 5 | 1 | Message type | 1 means absolute top-of-book update |
| 6 | 2 | Flags | Must be zero |
| 8 | 8 | Sequence | Nonzero per-symbol monotonically increasing sequence |
| 16 | 4 | Symbol ID | Unsigned integer from 0 through 1023 |
| 20 | 8 | Bid price ticks | Positive integer price in instrument ticks |
| 28 | 8 | Ask price ticks | Positive integer price in instrument ticks |
| 36 | 4 | Bid size | Positive displayed quantity |
| 40 | 4 | Ask size | Positive displayed quantity |

A quote is rejected if either price or size is zero, or if bid exceeds ask. A locked quote where bid equals ask is allowed.

MDF1 is a small synthetic protocol, not an exchange standard. It intentionally carries absolute top-of-book state so the consumer can apply a valid later update after detecting a gap. Real exchange feeds often have different message schemas and recovery requirements.

## Generator behavior

The generator creates a little-endian classic PCAP with Ethernet/IPv4/UDP frames and one MDF1 message per packet. It interleaves symbols in a deterministic round-robin order. Each symbol has its own sequence counter.

The optional zero-based gap index skips one sequence value for a symbol that has already appeared earlier in the capture. A gap index in the first symbol round is rejected because there is no prior sequence baseline to compare against. The optional invalid index creates a crossed quote. These controls make two operational conditions visible in the final counters without requiring an external capture.

The capture timestamp advances in synthetic increments. It is useful for checking PCAP parsing, but it should not be interpreted as synchronized exchange time.
