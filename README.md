# FieldDrop

A reliable file transfer protocol built on top of UDP using C++17, with an independent Python network fault simulator and automated end-to-end testing suite.

FieldDrop implements application-layer reliability over an unreliable transport protocol using Stop-and-Wait ARQ, sequence numbers, acknowledgments, retransmissions and CRC-32 packet validation.

## Features

- Reliable binary file transfer over IPv4 UDP
- Stop-and-Wait Automatic Repeat Request (ARQ)
- Packet serialization using network byte order
- CRC-32 packet integrity validation
- Automatic timeout-based retransmissions
- Duplicate packet detection
- Session and endpoint validation
- Temporary file handling and output protection
- Configurable network fault simulation
- Automated end-to-end testing
- SHA-256 and byte-by-byte file verification

## Architecture

```mermaid
flowchart LR
    A[Input File] --> B[C++ Sender]
    B <-->|UDP Datagrams| C[Python Fault Simulator]
    C <-->|UDP Datagrams| D[C++ Receiver]
    D --> E[Output File]
```

The sender and receiver can communicate directly or through the optional UDP relay.

The relay can introduce packet loss, delay, duplication and corruption to evaluate protocol reliability under adverse network conditions.

## Technology Stack

| Technology | Purpose |
|---|---|
| C++17 | Core protocol implementation |
| Python 3 | Network simulation and test automation |
| UDP / IPv4 | Network communication |
| zlib | CRC-32 checksums |
| GoogleTest | Unit and integration testing |
| GNU Make | Build automation |
| Linux / WSL | Development and execution |
| Git | Version control |

## Getting Started

### Prerequisites

On Ubuntu or WSL:

```bash
sudo apt update
sudo apt install -y build-essential zlib1g-dev libgtest-dev python3
```

### Build

```bash
make
```

This generates two executables:

- `fielddrop-send`
- `fielddrop-recv`

### Quick Start

Start the receiver in one terminal:

```bash
./fielddrop-recv /tmp/fielddrop-received.txt 43000
```

Start the sender in another terminal:

```bash
./fielddrop-send examples/sample.txt 127.0.0.1 43000
```

Verify the received file:

```bash
sha256sum examples/sample.txt /tmp/fielddrop-received.txt
cmp examples/sample.txt /tmp/fielddrop-received.txt
```

The receiver must be started first. Use a new output filename for each transfer because existing files are not overwritten.

## Network Fault Simulation

The Python UDP relay allows controlled fault injection without modifying the sender or receiver.

| Option | Description |
|---|---|
| `--drop-data 1` | Drop the first transmission of DATA 1 |
| `--drop-ack 1` | Drop the first ACK for sequence 1 |
| `--delay-data 1` | Delay DATA 1 |
| `--delay-ms 200` | Configure delay duration |
| `--duplicate-data 1` | Duplicate DATA 1 |
| `--corrupt-data 1` | Corrupt the payload of DATA 1 |
| `--listen-port 43001` | Configure relay listening port |
| `--receiver-port 43000` | Configure receiver destination port |

Each configured fault is applied once per relay run.

### Combined Fault Example

Terminal 1:

```bash
./fielddrop-recv /tmp/fielddrop-fault-output.bin 43000
```

Terminal 2:

```bash
python3 tools/udp_relay.py \
    --drop-data 1 \
    --drop-ack 2 \
    --delay-data 3 \
    --delay-ms 200 \
    --duplicate-data 4 \
    --corrupt-data 5
```

Terminal 3:

```bash
./fielddrop-send tests/fixtures/kathara_8k.bin 127.0.0.1 43001
```

Verify the transferred file:

```bash
cmp tests/fixtures/kathara_8k.bin /tmp/fielddrop-fault-output.bin
```

Stop the relay with Ctrl+C to display its statistics.

## Testing

Run the C++ unit and integration tests:

```bash
make test
```

Run the protocol packet-vector checks:

```bash
make test_vectors
```

Run the automated network test suite:

```bash
python3 tools/run_tests.py
```

The automated suite manages process startup, UDP port allocation,
fault injection, exit-code verification, file integrity checks
and process cleanup.

### Verified Test Results

| Test Category | Passed |
|---|---:|
| Packet unit tests | 26 |
| UDP socket unit tests | 12 |
| C++ integration tests | 1 |
| Protocol packet vectors | 5 |
| Automated network scenarios | 8 |

### Automated Network Scenarios

| Scenario | Result | Sender Duration |
|---|---|---:|
| Empty file | PASS | 4 ms |
| Normal transfer | PASS | 4 ms |
| DATA packet loss | PASS | 517 ms |
| ACK packet loss | PASS | 516 ms |
| Packet delay | PASS | 215 ms |
| Packet duplication | PASS | 8 ms |
| Packet corruption | PASS | 517 ms |
| Combined network faults | PASS | 1723 ms |

These results are from a local Linux/WSL test run.
Execution times are environment-dependent and exclude receiver shutdown.

Generated logs and JSON test reports are saved under:

```text
build/test-results/
```

## Performance Evaluation

A historical field trial evaluated the effect of reusing a DATA packet
and its payload buffer instead of allocating a new packet for every chunk.

The experiment used a 29,696-byte simulated weather dataset and
controlled packet loss.

| Measurement | Baseline | Modified |
|---|---:|---:|
| Mean sender execution time | 0.587 s | 0.677 s |
| Mean peak memory | 4409.33 KiB | 4529.33 KiB |

The measurements did not demonstrate a performance improvement.
However, transfer correctness was preserved across all trials.

See [benchmark results](benchmarks/results.csv) for the recorded data.

## Repository Structure

```text
FieldDrop/
├── src/              # C++ protocol implementation
├── tests/
│   ├── unit/         # Unit tests
│   ├── integration/  # Integration tests
│   ├── fixtures/     # Binary test inputs
│   └── tools/        # Protocol testing utilities
├── tools/            # UDP relay and automated test runner
├── benchmarks/       # Historical experiments and measurements
├── docs/             # Technical documentation
├── examples/         # Example input files
├── Makefile
└── README.md
```

## Limitations

- Maximum file size: 256 KiB (262,144 bytes).
- Stop-and-Wait permits only one outstanding DATA packet.
- IPv4 UDP communication only.
- The fault simulator supports one sender per run.
- The fault simulator currently operates on localhost.
- No encryption or cryptographic peer authentication.
- Intended for educational and experimental use, not production deployment.

## Project Background

FieldDrop originated as a collaborative computer networking project
at the University of Lethbridge.

The portfolio version extends the original implementation with
repository restructuring, an independent Python network fault
simulator and automated end-to-end testing.

### Contributors

- **Raiyan Anwar** — Sender, packet serialization, UDP sockets, testing, benchmarking and portfolio development.
- **Afull Nii** — Receiver implementation and testing.
- **Black Skylar** — Original project report and diagrams.

See [ACKNOWLEDGMENTS.md](ACKNOWLEDGMENTS.md) for development assistance.


## Technical Documentation

- [System Architecture](docs/architecture.md)
- [Protocol Specification](docs/protocol.md)
- [Testing and Verification](docs/testing.md)
- [Performance Evaluation](docs/performance.md)

## Continuous Integration

FieldDrop uses GitHub Actions to automatically build and
test the project on Ubuntu.

The CI pipeline verifies:

- C++ compilation
- Unit and integration tests
- Protocol packet vectors
- Python syntax validation
- Automated network fault scenarios

Test logs and JSON reports are uploaded as workflow artifacts.

To run the complete test suite locally:

```bash
make test_all
```

## Continuous Integration

FieldDrop uses GitHub Actions to automatically build and
test the project on Ubuntu.

The CI pipeline verifies:

- C++ compilation
- Unit and integration tests
- Protocol packet vectors
- Python syntax validation
- Automated network fault scenarios

Test logs and JSON reports are uploaded as workflow artifacts.

To run the complete test suite locally:

```bash
make test_all
```
