# Testing and Verification

## Testing Strategy

FieldDrop uses multiple testing layers to verify packet
handling, network communication and complete file transfers.

| Layer | Purpose |
|---|---|
| Unit tests | Validate individual modules |
| Integration tests | Validate module interaction |
| Packet vectors | Verify encoded bytes and CRC values |
| Network tests | Verify complete file transfers |
| Fault injection | Evaluate reliability under network faults |

## C++ Tests

Run:

```bash
make test
```

Previously verified results:

| Test Suite | Passed |
|---|---:|
| Packet | 26 |
| UDP Socket | 12 |
| Integration | 1 |
| Total | 39 |

## Protocol Test Vectors

Run:

```bash
make test_vectors
```

The packet-vector checker verifies expected packet
serialization and CRC-32 values.

Five packet vectors have previously passed.

## Automated Network Tests

Run:

```bash
python3 tools/run_tests.py
```

The test runner automatically:

1. Builds the sender and receiver.
2. Allocates available UDP ports.
3. Starts the receiver and relay.
4. Waits for process readiness.
5. Starts the sender.
6. Checks process exit codes.
7. Verifies SHA-256 hashes.
8. Compares file contents byte by byte.
9. Checks that configured faults were injected.
10. Saves logs and cleans up processes.

## Verified Network Test Results

| Scenario | Result | Sender Time |
|---|---|---:|
| Empty file | PASS | 4 ms |
| Normal transfer | PASS | 4 ms |
| DATA loss | PASS | 517 ms |
| ACK loss | PASS | 516 ms |
| Packet delay | PASS | 215 ms |
| Packet duplication | PASS | 8 ms |
| Packet corruption | PASS | 517 ms |
| Combined faults | PASS | 1723 ms |

All eight scenarios passed in the recorded local test run.

Execution times are environment-dependent and exclude
receiver shutdown.

## Combined Fault Scenario

| Sequence | Injected Fault | Expected Recovery |
|---|---|---|
| DATA 1 | Packet loss | Retransmission |
| ACK 2 | ACK loss | DATA retransmission |
| DATA 3 | 200 ms delay | Successful delivery |
| DATA 4 | Duplication | Duplicate suppression |
| DATA 5 | Payload corruption | CRC rejection and retransmission |

The combined test transferred an 8192-byte binary file.

The original and received files had identical SHA-256
hashes and passed byte-by-byte comparison.

## Generated Evidence

```text
build/test-results/
├── summary.json
└── combined_faults/
    ├── sender.log
    ├── receiver.log
    ├── relay.log
    └── result.json
```

Each scenario has its own directory containing process
logs and a JSON result.

Generated evidence is excluded from version control.

## Historical Testing

The original academic implementation was also tested
using university-provided protocol and reference-peer tools.

Historical testing included 18 protocol scenarios and
four reference-peer interoperability scenarios.

Those tools are not required by the independent Python
network test suite.

## Current Coverage Limitations

The independent network suite does not yet automate:

- Maximum-size file transfers
- Oversized input rejection
- Existing output file protection
- Permanent packet loss
- Retry exhaustion
- Wrong-session and wrong-endpoint injection
- FIN_ACK loss

Dynamic port allocation reduces port conflicts but cannot
eliminate the possibility of a port allocation race.
