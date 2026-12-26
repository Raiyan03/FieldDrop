# Field Trial

## Input File

weather.csv contains 1000 simulated weather readings.
The file size is 29696 bytes.

The dataset was generated using a fixed random seed of 11.

## Fault Settings

1. drop:c2s:DATA:1:first
   Drops the first transmission of DATA packet 1.

2. delay:c2s:DATA:1:first
   Delays the first transmission of DATA packet 1.

The packet loss setting was selected for the before and
after comparison.

## Implementation Change

The baseline sender creates a new payload vector and DATA
packet for every chunk.

The modified sender reuses one DATA packet with a reserved
512-byte payload buffer. This reduces repeated allocations
and avoids copying a separate payload vector into the packet.

Both implementations read the complete input file before
transmission, preserving the fixed file snapshot.

## Results

| Trial | Time (seconds) | Peak Memory (KiB) |
|---|---:|---:|
| Before 1 | 0.60 | 4460 |
| Before 2 | 0.57 | 4444 |
| Before 3 | 0.59 | 4324 |
| After 1 | 0.68 | 4532 |
| After 2 | 0.66 | 4532 |
| After 3 | 0.69 | 4524 |

Baseline average time: 0.587 seconds
Modified average time: 0.677 seconds

Baseline average memory: 4409.33 KiB
Modified average memory: 4529.33 KiB

The separate delay trial completed in 0.27 seconds
with a peak memory usage of 4444 KiB.

## Correctness

All transfers completed successfully with sender and
receiver exit codes of 0.

All received files matched the original SHA-256 hash.
The relay logs confirmed the intended packet drops.

## Conclusion

Although the modified implementation reduces repeated
payload allocations and copying, the measurements did
not show an improvement in execution time or peak memory.

Average execution time increased by approximately 15.34%,
and average peak memory increased by approximately 2.72%.

The small input size, retransmission delay and differences
in system load may have influenced the measurements.
The trials were also conducted at different times.

The results do not demonstrate a performance improvement,
but transfer correctness was preserved.

## Evidence

- `weather.csv`: Simulated weather dataset
- `results.csv`: Recorded measurements
- `hashes.txt`: SHA-256 verification
- `hypothesis.md`: Experiment hypothesis
- `traces/before_1/` to `traces/before_3/`: Baseline logs
- `traces/after_1/` to `traces/after_3/`: Modified logs
- `traces/delay_test/`: Separate delay experiment

The original baseline and modified source snapshots are
preserved in the local academic archive.

These measurements are historical results from the
original academic field trial.
