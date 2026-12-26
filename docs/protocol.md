# FieldDrop Protocol Specification

## Protocol Parameters

| Parameter | Value |
|---|---|
| Transport | IPv4 UDP |
| Protocol version | 1 |
| Magic number | 0x4644 |
| Header size | 20 bytes |
| Maximum payload | 512 bytes |
| Maximum file size | 262,144 bytes |
| Sender timeout | 500 ms |
| Maximum transmissions per packet | 10 |
| Receiver inactivity timeout | 15 seconds |
| Receiver FIN linger | 6 seconds |
| Byte order | Network byte order |

## Packet Format

Every packet contains a fixed 20-byte header followed
by an optional payload.

| Offset | Size | Field |
|---:|---:|---|
| 0 | 2 bytes | Magic number |
| 2 | 1 byte | Protocol version |
| 3 | 1 byte | Packet type |
| 4 | 4 bytes | Session ID |
| 8 | 4 bytes | Sequence number |
| 12 | 2 bytes | Payload length |
| 14 | 2 bytes | Reserved |
| 16 | 4 bytes | CRC-32 |
| 20 | 0-512 bytes | Payload |

All multi-byte integer fields use network byte order.

The reserved field must be zero.

The datagram length must match the declared payload
length plus the 20-byte header.

## Packet Types

| Type | ID | Sequence | Payload |
|---|---:|---|---|
| HELLO | 1 | 0 | 4-byte file size |
| DATA | 2 | Starts at 1 | 1-512 bytes |
| ACK | 3 | Acknowledged sequence | None |
| FIN | 4 | Next sequence | None |
| FIN_ACK | 5 | FIN sequence | None |

## Normal Transfer

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Receiver

    S->>R: HELLO (seq=0, file size)
    R-->>S: ACK (seq=0)
    S->>R: DATA (seq=1)
    R-->>S: ACK (seq=1)
    S->>R: DATA (seq=2)
    R-->>S: ACK (seq=2)
    S->>R: FIN (seq=3)
    R-->>S: FIN_ACK (seq=3)
    Note over R: FIN linger period
```

## Sender State Transitions

```mermaid
stateDiagram-v2
    [*] --> SendHello
    SendHello --> SendData: ACK 0, nonempty file
    SendHello --> SendFin: ACK 0, empty file
    SendData --> SendData: ACK, more data
    SendData --> SendFin: Final DATA acknowledged
    SendFin --> Complete: FIN_ACK
    SendHello --> SendHello: Timeout, retries remain
    SendData --> SendData: Timeout, retries remain
    SendFin --> SendFin: Timeout, retries remain
    SendHello --> Failed: Attempts exhausted
    SendData --> Failed: Attempts exhausted
    SendFin --> Failed: Attempts exhausted
    Complete --> [*]
    Failed --> [*]
```

## Reliability Mechanisms

### Packet Loss

When an expected acknowledgment is not received within
500 ms, the sender retransmits the current packet.

A maximum of ten transmissions is permitted, including
the initial transmission.

### ACK Loss

```mermaid
sequenceDiagram
    participant S as Sender
    participant R as Receiver

    S->>R: DATA 1
    Note over R: Write payload once
    R--xS: ACK 1 lost
    Note over S: 500 ms timeout
    S->>R: DATA 1 retransmission
    Note over R: Recognize duplicate
    R-->>S: ACK 1
    S->>R: DATA 2
```

The receiver acknowledges a duplicate of the previously
accepted DATA packet without writing its payload again.

### Packet Corruption

CRC-32 is calculated over header bytes 0 through 15
and the payload, excluding the CRC field itself.

Corrupted packets fail validation and are discarded.
The sender subsequently retransmits after its timeout.

### Session Validation

Packets carry a nonzero session identifier.

The active session and peer endpoint are checked to
prevent unrelated datagrams from advancing the transfer.

### Transfer Completion

The receiver accepts FIN only when the expected file
contents have been received.

After successfully saving the file, it sends FIN_ACK.

The receiver remains available during the FIN linger
period to acknowledge repeated FIN packets.

## File Size and Sequencing

An 8192-byte file requires:

- One HELLO packet
- Sixteen DATA packets
- One FIN packet

DATA sequences range from 1 through 16.
The FIN sequence is 17.

An empty file requires no DATA packets.
