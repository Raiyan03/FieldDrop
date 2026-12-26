# Performance Evaluation

## Objective

Evaluate whether reusing a DATA packet and its payload
buffer improves sender execution time or peak memory usage.

## Implementation Change

The baseline implementation creates a new payload vector
and DATA packet for each file chunk.

The modified implementation reserves a 512-byte payload
buffer and reuses the DATA packet across transmissions.

Both implementations retain the complete input file
snapshot before transmission.

## Experimental Setup

| Parameter | Value |
|---|---|
| Dataset | Simulated weather station readings |
| Number of readings | 1000 |
| File size | 29,696 bytes |
| Random seed | 11 |
| Network fault | First DATA packet dropped once |
| Baseline trials | 3 |
| Modified trials | 3 |
| Measurements | Sender time and peak memory |

## Recorded Results

| Trial | Baseline Time | Modified Time | Baseline Memory | Modified Memory |
|---|---:|---:|---:|---:|
| 1 | 0.60 s | 0.68 s | 4460 KiB | 4532 KiB |
| 2 | 0.57 s | 0.66 s | 4444 KiB | 4532 KiB |
| 3 | 0.59 s | 0.69 s | 4324 KiB | 4524 KiB |
| Mean | 0.587 s | 0.677 s | 4409.33 KiB | 4529.33 KiB |

## Observed Changes

| Metric | Change |
|---|---:|
| Mean execution time | +15.34% |
| Mean peak memory | +2.72% |

The measurements did not demonstrate a performance
improvement.

The implementation reduces repeated payload allocation
and copying, but this did not translate into lower
measured execution time or peak memory usage.

## Separate Delay Trial

A separate baseline trial introduced a 200 ms delay
to the first DATA packet.

| Metric | Result |
|---|---:|
| Sender execution time | 0.27 seconds |
| Peak memory | 4444 KiB |
| File integrity | Verified |

## Experimental Limitations

- Only three trials were performed per implementation.
- The dataset was relatively small.
- Retransmission timeout contributed substantially to execution time.
- Trials were conducted at different times.
- System load may have varied.
- Allocation counts were not directly measured.

The experiment cannot establish that the implementation
change caused the observed increases.

## Stop-and-Wait Throughput

Stop-and-Wait permits only one outstanding DATA packet.

An idealized payload throughput estimate is:

```text
Throughput = Payload bits / Packet acknowledgment cycle time
```

For a 512-byte payload and an acknowledgment cycle
of approximately 20 ms:

```text
Throughput = (512 * 8) / 0.020
           = 204,800 bits/second
           = 204.8 kbit/s
```

This is a theoretical estimate, not a measured benchmark.

Higher latency reduces achievable throughput because
the sender must wait before transmitting the next packet.

## Conclusion

The experiment did not support the original performance
hypothesis.

However, all recorded transfers preserved file integrity.

Future experiments should use larger workloads, more
repetitions, controlled system conditions and direct
allocation profiling.

## Supporting Data

- [Recorded measurements](../benchmarks/results.csv)
- [Experiment hypothesis](../benchmarks/hypothesis.md)
- [Weather dataset](../benchmarks/weather.csv)
- [SHA-256 verification](../benchmarks/hashes.txt)
- [Historical experiment logs](../benchmarks/traces/)
