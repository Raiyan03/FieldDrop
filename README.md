# FieldDrop — Group 11

FieldDrop is a file transfer program built using UDP sockets in C++. It uses the Stop-and-Wait protocol to transfer files reliably between a sender and a receiver.

The project consists of two programs, `fielddrop-send` and `fielddrop-recv`, along with shared Packet and UDP Socket classes.

## Building the Project

The project is written in C++17 and runs on Linux. It requires `g++`, `make`, and zlib.

To compile both programs, run:

```bash
make clean
make
```

## Running the Programs

Open two terminals in the project directory.

**Terminal 1 — Receiver**

```bash
./fielddrop-recv received.zip 45000
```

**Terminal 2 — Sender**

```bash
./fielddrop-send project.zip 127.0.0.1 45000
```

The Receiver should be started first. The Sender reads the input file and transfers it to the Receiver, which saves it using the output filename provided.

Any file can be transferred regardless of its format, as long as it is within the 256 KiB size limit.

If the file is located in the root directory of the project, you can directly use its filename, like `project.zip`, without providing the full path.

Files in other directories can also be transferred by specifying their relative or absolute paths.

For local testing, we use `127.0.0.1`. The port can be changed as long as both programs use the same receiver port.

## Project Files

- `sender.h / sender.cpp` — Handles file transmission, acknowledgments, timeouts and retransmissions.
- `receiver.cpp` — Receives packets, sends acknowledgments and saves the file.
- `packet.h / packet.cpp` — Handles packet encoding, decoding, validation and CRC-32.
- `udp_socket.h / udp_socket.cpp` — Handles UDP socket creation, sending and receiving datagrams.

## Testing

We used GoogleTest to test the Packet and UDP Socket classes, including packet validation, CRC checks, UDP communication and edge cases.

To run the tests:

```bash
make test
```
We also implemented an ABC packet-vector checker to verify that the packet encoder produces the expected packet bytes and CRC values.

To build and run the packet-vector tests:

```bash
make test_vector
```
The results are displayed in the terminal and saved to:

```bash
tests/packet_vector_output.txt
```

To view the saved results:

```bash
cat tests/packet_vector_output.txt
```

We also tested file transfers locally by running the Sender and Receiver in separate terminals.

To verify that a transferred file matches the original:

```bash
cmp project.zip received.zip
```

If there is no output, the files are identical.

## Final Project Testing

All 18 protocol test cases were completed successfully using the FieldDrop Course Tools. We also tested interoperability with the reference Sender and Receiver under packet loss conditions.

The test results, commands, SHA-256 comparisons and fault traces are documented in `evidence/`.

## Field Trial

We generated a CSV file containing 1000 simulated weather station readings and tested its transfer under packet loss and packet delay.

The original Sender created a new payload vector and DATA packet for every chunk. We modified it to reuse a single DATA packet with a 512-byte payload buffer, reducing repeated memory allocations and copying.

The Sender still reads the complete input file before transmission.

We measured peak memory usage and execution time over three trials before and three trials after the change. The results did not show an improvement in either measurement. However, all transfers completed successfully with matching SHA-256 hashes.

All 18 protocol tests and all four reference-peer interoperability tests passed after the modification.

The experimental results, logs and source versions are available in `field-trial/`.

## Notes

- The maximum supported file size is 256 KiB (262,144 bytes).
- The Receiver will not overwrite an existing output file.
- The Sender retries packets if acknowledgments are not received.
- Files are transferred in binary format, so different file types are supported.
- The Sender and Receiver must use the same destination port.