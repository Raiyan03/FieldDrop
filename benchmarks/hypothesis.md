# Field Trial Hypothesis

## Baseline
The original sender creates a new payload vector and copies it
into a new DATA packet for every chunk.

## Implementation Change
The modified sender creates one DATA packet outside the loop,
reserves 512 bytes for its payload, and reuses the payload
buffer throughout the transfer.

The complete input file is still read before transmission.

## Hypothesis
Reusing the payload buffer should reduce repeated memory
allocations and copying. This may reduce execution time
and memory usage without affecting transfer correctness.

## Measurements
- Sender execution time
- Peak memory usage
- SHA-256 verification
- Sender and receiver exit codes

Both versions use the same input file and packet loss rule.

The revised hypothesis was discussed before the new trials,
but this document was updated after the measurements.
