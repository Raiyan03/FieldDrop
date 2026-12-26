import argparse
import heapq
import select
import socket
import struct
import time

HEADER_FORMAT = "!HBBIIHHI"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)

PACKET_TYPES = {
    1: "HELLO",
    2: "DATA",
    3: "ACK",
    4: "FIN",
    5: "FIN_ACK",
}


def parse_header(data):
    if len(data) < HEADER_SIZE:
        return None

    return struct.unpack_from(HEADER_FORMAT, data)


def describe_packet(data):
    header = parse_header(data)

    if header is None:
        return "Invalid header: packet too short"

    magic, version, packet_type, session_id, sequence, \
        payload_length, reserved, crc = header

    type_name = PACKET_TYPES.get(packet_type, "UNKNOWN")

    return (
        f"{type_name} | "
        f"session={session_id} | "
        f"seq={sequence} | "
        f"payload={payload_length} B | "
        f"total={len(data)} B"
    )


def log(message):
    timestamp = time.monotonic() - START_TIME
    print(f"[{timestamp:9.3f}s] {message}", flush=True)


def parse_args():
    parser = argparse.ArgumentParser(
        description="FieldDrop UDP network fault simulator"
    )

    parser.add_argument("--listen-port", type=int, default=43001)
    parser.add_argument("--receiver-port", type=int, default=43000)

    parser.add_argument("--drop-data", type=int)
    parser.add_argument("--drop-ack", type=int)
    parser.add_argument("--delay-data", type=int)
    parser.add_argument("--delay-ms", type=int, default=200)
    parser.add_argument("--duplicate-data", type=int)
    parser.add_argument("--corrupt-data", type=int)

    args = parser.parse_args()

    for port in (args.listen_port, args.receiver_port):
        if not 1 <= port <= 65535:
            parser.error("Ports must be between 1 and 65535")

    if args.listen_port == args.receiver_port:
        parser.error("Relay and receiver ports must differ")

    for sequence in (
        args.drop_data,
        args.delay_data,
        args.duplicate_data,
        args.corrupt_data,
    ):
        if sequence is not None and sequence < 1:
            parser.error("DATA sequence numbers must be positive")

    if args.drop_ack is not None and args.drop_ack < 0:
        parser.error("ACK sequence must be non-negative")

    if args.delay_ms < 0:
        parser.error("Delay must be non-negative")

    return args


def main():
    args = parse_args()

    relay_address = ("127.0.0.1", args.listen_port)
    receiver_address = ("127.0.0.1", args.receiver_port)

    sender_address = None
    applied_faults = set()
    pending = []
    queue_id = 0

    stats = {
        "received": 0,
        "forwarded": 0,
        "dropped": 0,
        "delayed": 0,
        "duplicated": 0,
        "corrupted": 0,
    }

    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay:
        relay.bind(relay_address)

        log(f"Relay listening on {relay_address}")
        log(f"Receiver: {receiver_address}")

        def forward(data, destination, direction):
            relay.sendto(data, destination)
            stats["forwarded"] += 1
            log(f"FORWARDED {direction}: {describe_packet(data)}")

        try:
            while True:
                # Forward delayed packets when their timers expire.
                now = time.monotonic()

                while pending and pending[0][0] <= now:
                    _, _, packet, destination, direction = \
                        heapq.heappop(pending)

                    forward(packet, destination, direction)

                # Wait for incoming data or the next delayed packet.
                timeout = None

                if pending:
                    timeout = max(
                        0, pending[0][0] - time.monotonic()
                    )

                readable, _, _ = select.select(
                    [relay], [], [], timeout
                )

                if not readable:
                    continue

                data, source = relay.recvfrom(65535)
                stats["received"] += 1

                # Determine packet direction.
                if source == receiver_address:
                    if sender_address is None:
                        continue

                    destination = sender_address
                    direction = "Receiver -> Sender"
                    from_sender = False

                else:
                    if sender_address is None:
                        sender_address = source

                    if source != sender_address:
                        continue

                    destination = receiver_address
                    direction = "Sender -> Receiver"
                    from_sender = True

                header = parse_header(data)

                if header is None:
                    forward(data, destination, direction)
                    continue

                packet_type = header[2]
                sequence = header[4]

                is_data = from_sender and packet_type == 2
                is_ack = not from_sender and packet_type == 3

                # DATA packet loss.
                if (
                    is_data
                    and sequence == args.drop_data
                    and "drop-data" not in applied_faults
                ):
                    applied_faults.add("drop-data")
                    stats["dropped"] += 1
                    log(f"DROPPED {direction}: {describe_packet(data)}")
                    continue

                # ACK packet loss.
                if (
                    is_ack
                    and sequence == args.drop_ack
                    and "drop-ack" not in applied_faults
                ):
                    applied_faults.add("drop-ack")
                    stats["dropped"] += 1
                    log(f"DROPPED {direction}: {describe_packet(data)}")
                    continue

                # Packet corruption.
                if (
                    is_data
                    and sequence == args.corrupt_data
                    and "corrupt-data" not in applied_faults
                    and len(data) > HEADER_SIZE
                ):
                    applied_faults.add("corrupt-data")
                    stats["corrupted"] += 1

                    corrupted = bytearray(data)

                    # Flip one bit in the payload.
                    # Leave the original CRC unchanged.
                    corrupted[HEADER_SIZE] ^= 0x01

                    data = bytes(corrupted)

                    log(f"CORRUPTED {direction}: {describe_packet(data)}")

                # Packet delay without blocking the relay.
                if (
                    is_data
                    and sequence == args.delay_data
                    and "delay-data" not in applied_faults
                ):
                    applied_faults.add("delay-data")
                    stats["delayed"] += 1

                    release_time = (
                        time.monotonic() + args.delay_ms / 1000
                    )

                    queue_id += 1

                    heapq.heappush(
                        pending,
                        (
                            release_time,
                            queue_id,
                            data,
                            destination,
                            direction,
                        )
                    )

                    log(
                        f"DELAYED {args.delay_ms} ms "
                        f"{direction}: {describe_packet(data)}"
                    )

                    continue

                # Normal forwarding.
                forward(data, destination, direction)

                # Packet duplication.
                if (
                    is_data
                    and sequence == args.duplicate_data
                    and "duplicate-data" not in applied_faults
                ):
                    applied_faults.add("duplicate-data")
                    stats["duplicated"] += 1

                    log(f"DUPLICATED {direction}: {describe_packet(data)}")
                    forward(data, destination, direction)

        except KeyboardInterrupt:
            log("Relay stopped.")

        finally:
            print("\n--- Relay Statistics ---")

            for name, value in stats.items():
                print(f"{name.capitalize():12}: {value}")

            print(f"{'Pending':12}: {len(pending)}")


if __name__ == "__main__":
    START_TIME = time.monotonic()
    main()
