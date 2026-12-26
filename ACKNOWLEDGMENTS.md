Record substantial documentation, code, and AI assistance here. For each item, state what it helped with and what the group tested or verified independently.


# Acknowledgments

## AI Assistance

### 1. Packet Module - CRC-32 Validation
AI was used to help review and improve the CRC-32 implementation, particularly the use of the zlib `crc32()` function for calculating checksums over packet headers and payloads. Via providing example of how to use it.

### 2. UDP Socket Module - Timeout and Error Handling
AI was used to improve timeout handling in `receiveFrom()`, including the use of `std::chrono::steady_clock` and handling interrupted system calls (`EINTR`) with `poll()` and `recvfrom()`.

### 3. AI also assisted with generating the simulated weather dataset

### 3. AI-Assisted Testing
AI was used to generate additional GoogleTest cases to test edge cases and identify possible issues in our implementation.

These included:
- **Packet module:** Invalid packet types, zero session IDs, incorrect payload lengths, invalid sequence numbers, and malformed packets with recalculated CRC-32 values.
- **UDP Socket module:** Negative and zero timeouts, invalid destination addresses, operations on closed sockets, and empty UDP datagrams.

These additional tests helped us identify and improve error handling, particularly for closed-socket operations.

## Verification

We wrote and ran unit tests to verify the functionality of the AI-assisted parts, including CRC-32 validation, packet encoding/decoding, UDP communication, and timeout handling.

The AI-generated edge-case tests were reviewed by us, executed using GoogleTest, and used to identify and fix issues in our implementation.

All 39 GoogleTests passed. We also independently verified the complete Sender and Receiver using FieldDrop Course Tools. All eight required Checkpoint 1 test runs passed, including both interoperability tests with the reference implementations. Supporting logs and SHA-256 comparisons are documented in `evidence/README.md`.