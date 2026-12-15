# Recorded Market Data Replay

Release build on an Apple Silicon Mac (arm64) with AppleClang 21.0.0. The workload is synthetic MDF1 over offline UDP PCAP. The [reproduction commands](../README.md#reproduce-recovery-and-queue-overload) use 32 symbols and one snapshot every 64 sequences per symbol.

## Recovery

| Capture | Packets read | Gaps | Deltas blocked | Recoveries | Trusted / stale symbols | Trusted-book checksum |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Clean | 200,000 | 0 | 0 | 0 | 32 / 0 | 18359773710400622629 |
| Packet 500 omitted | 199,999 | 1 | 48 | 1 | 32 / 0 | 18359773710400622629 |
| Same omission, capture ends after 1,000 scheduled events | 999 | 1 | 15 | 0 | 31 / 1 | 8840769812521632324 |

The recovered replay converged to the clean final quote state. Ending before the recovery snapshot kept the affected symbol outside the trusted book. The regression test also covers rejecting an older snapshot, accepting one at the watermark, preserving an unaffected symbol, and continuing to support legacy absolute updates.

## Queue overload

Five replays per policy of the same 200,000-packet clean capture. The consumer sleeps for a requested 2 ms every 2,048 processed events. The table reports the median of each per-run statistic. Percentiles are histogram upper bounds.

| Queue policy | Processed | Queue drops | Feed gaps | Deltas blocked | Recoveries | Queue p99 / p99.9 | Processed events/s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Backpressure | 200,000 | 0 | 0 | 0 | 0 | 8.389 / 8.389 ms | 745,173 |
| Drop new | 18,432 | 181,568 | 192 | 4,677 | 192 | 8.389 / 8.389 ms | 743,106 |

Backpressure preserved the clean checksum in all five trials. Drop-new processed only about 9% of the input in the median trial even though the processed rate and queue latency buckets looked similar. Each mode stalls according to its own processed count. The elapsed time is therefore different between policies. These measurements are sensitive to scheduling, warm file caching, and the injected pause, and describe the local replay pipeline.
