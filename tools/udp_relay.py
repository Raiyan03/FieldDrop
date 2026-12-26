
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

    magic, version, packet_type, session_id, sequence, \
        payload_length, reserved, crc = struct.unpack_from(
            HEADER_FORMAT, data
        )

    type_name = PACKET_TYPES.get(packet_type, "UNKNOWN")

    return (
        f"{type_name} | "
        f"session={session_id} | "
        f"seq={sequence} | "
        f"payload={payload_length} B | "
        f"total={len(data)} B"
    )


def main():
    sender_address = None

    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay:
        relay.bind(RELAY_ADDRESS)

        print(f"Relay listening on {RELAY_ADDRESS}", flush=True)
        print(f"Receiver: {RECEIVER_ADDRESS}", flush=True)

        try:
            while True:
                data, source = relay.recvfrom(65535)

                if source == RECEIVER_ADDRESS:
                    if sender_address is not None:
                        relay.sendto(data, sender_address)
                        print(
                            f"Receiver -> Sender: {describe_packet(data)}",
                            flush=True
                        )
                else:
                    if sender_address is None:
                        sender_address = source

                    if source != sender_address:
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

