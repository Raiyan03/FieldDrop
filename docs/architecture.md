# System Architecture

## Overview

FieldDrop implements reliable application-layer file transfer
over IPv4 UDP using a Stop-and-Wait ARQ protocol.

The system separates protocol logic, packet serialization,
network communication and testing infrastructure.

## Component Diagram

```mermaid
flowchart TB
    subgraph Sender Application
        A[Input File] --> B[Sender]
        B <--> C[Packet Module]
        B <--> D[UDP Socket]
    end

    D <-->|UDP| E[Optional Fault Simulator]

    E <-->|UDP| F

    subgraph Receiver Application
        F[UDP Socket] <--> G[Receiver]
        G <--> H[Packet Module]
        G --> I[Temporary File]
        I --> J[Final Output File]
    end
```

## Component Responsibilities

| Component | Responsibility |
|---|---|
| Sender | File loading, sequencing, acknowledgments and retransmissions |
| Receiver | Session management, packet validation and file reconstruction |
| Packet | Serialization, deserialization and CRC-32 validation |
| UDP Socket | Socket lifecycle, datagram transmission and timed reception |
| UDP Relay | Controlled network fault injection |
| Test Runner | Process orchestration and automated verification |

## Source Organization

| File | Purpose |
|---|---|
| src/sender.cpp | Sender implementation |
| src/sender.h | Sender interface |
| src/receiver.cpp | Receiver implementation |
| src/packet.cpp | Packet encoding and decoding |
| src/packet.h | Packet definitions |
| src/udp_socket.cpp | UDP socket implementation |
| src/udp_socket.h | UDP socket interface |
| tools/udp_relay.py | Network fault simulator |
| tools/run_tests.py | Automated network testing |

## Design Decisions

### UDP Transport

UDP provides datagram-based communication without built-in
delivery guarantees, ordering or retransmission.

FieldDrop implements these reliability mechanisms at the
application layer.

### Stop-and-Wait ARQ

The sender waits for an acknowledgment before advancing
to the next DATA packet.

This simplifies sequencing, retransmission and receiver state
management, but limits throughput on high-latency networks.

### Fixed Input Snapshot

The sender loads the complete input file before transmission.
This ensures that the transferred contents represent a fixed
snapshot of the input.

### Temporary Output File

The receiver writes incoming data to a temporary file.
The completed file is moved to its final destination after
successful transfer completion.

### Independent Testing Infrastructure

The Python relay operates independently of the C++ implementation.

Faults can therefore be introduced without changing the
protocol implementation being tested.

## Security Considerations

CRC-32 detects accidental packet corruption but does not
provide cryptographic integrity or authentication.

FieldDrop does not implement encryption, authenticated
sessions or production-grade security controls.
