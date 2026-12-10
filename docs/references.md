# References

These primary references inform the project's future Linux and high-performance networking boundaries. The current code does not use DPDK, AF_XDP, Linux socket timestamping, or a NIC.

## Linux AF_XDP

[AF_XDP documentation](https://docs.kernel.org/networking/af_xdp.html) describes UMEM frames and the FILL, COMPLETION, RX, and TX rings. It specifies single-producer/single-consumer ring ownership and explains copy versus zero-copy bind modes. A future adapter should report which mode the system actually obtained.

## DPDK ring library

[DPDK Ring Library documentation](https://doc.dpdk.org/guides/prog_guide/ring_lib.html) describes bounded FIFO rings, producer/consumer synchronization modes, and fixed-size tradeoffs. The local SPSC queue is a small educational queue and is not the DPDK implementation.

## Linux packet timestamping

[Linux timestamping documentation](https://docs.kernel.org/networking/timestamping.html) describes software and hardware timestamp generation and reporting. It reinforces why timestamp location and clock domain must be stated before a result is called network latency.
