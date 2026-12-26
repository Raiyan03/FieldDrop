import argparse
import socket
import struct

RELAY_ADDRESS = ("127.0.0.1", 43001)
RECEIVER_ADDRESS = ("127.0.0.1", 43000)

HEADER_FORMAT = "!HBBIIHHI"
HEADER_SIZE = struct.calcsize(HEADER_FORMAT)

PACKET_TYPES = {
    1: "HELLO",
    2: "DATA",
    3: "ACK",
    4: "FIN",
    5: "FIN_ACK",
}


def describe_packet(data):
    if len(data) < HEADER_SIZE:
        return "Invalid header: packet too short"

    (
        magic,
        version,
        packet_type,
        session_id,
        sequence,
        payload_length,
        reserved,
        crc,
    ) = struct.unpack_from(HEADER_FORMAT, data)

    type_name = PACKET_TYPES.get(packet_type, "UNKNOWN")

    return (
        f"{type_name} | "
        f"session={session_id} | "
        f"seq={sequence} | "
        f"payload={payload_length} B | "
        f"total={len(data)} B"
    )


def main():
    parser = argparse.ArgumentParser(
        description="FieldDrop UDP network fault simulator"
    )

    parser.add_argument(
        "--drop-data",
        type=int,
        default=None,
        help="Drop the first transmission of the specified DATA sequence"
    )

    args = parser.parse_args()

    if args.drop_data is not None and args.drop_data < 1:
        parser.error("--drop-data must be a positive sequence number")

    sender_address = None
    packet_dropped = False

    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay:
        relay.bind(RELAY_ADDRESS)

        print(f"Relay listening on {RELAY_ADDRESS}", flush=True)
        print(f"Receiver: {RECEIVER_ADDRESS}", flush=True)

        if args.drop_data is not None:
            print(
                f"Fault enabled: drop first DATA seq={args.drop_data}",
                flush=True
            )

        try:
            while True:
                data, source = relay.recvfrom(65535)

                # Receiver-to-sender forwarding
                if source == RECEIVER_ADDRESS:
                    if sender_address is not None:
                        relay.sendto(data, sender_address)

                        print(
                            f"Receiver -> Sender: {describe_packet(data)}",
                            flush=True
                        )

                # Sender-to-receiver forwarding
                else:
                    if sender_address is None:
                        sender_address = source

                    if source != sender_address:
                        continue

                    # Simulate one-time DATA packet loss
                    if len(data) >= HEADER_SIZE:
                        header = struct.unpack_from(
                            HEADER_FORMAT, data
                        )

                        packet_type = header[2]
                        sequence = header[4]

                        if (
                            packet_type == 2
                            and sequence == args.drop_data
                            and not packet_dropped
                        ):
                            packet_dropped = True

                            print(
                                f"DROPPED: {describe_packet(data)}",
                                flush=True
                            )

                            continue

                    relay.sendto(data, RECEIVER_ADDRESS)

                    print(
                        f"Sender -> Receiver: {describe_packet(data)}",
                        flush=True
                    )

        except KeyboardInterrupt:
            print("\nRelay stopped.")


if __name__ == "__main__":
    main()
