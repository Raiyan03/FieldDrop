
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "packet.h"
#include "udp_socket.h"

namespace fielddrop {

// Sender manages one file transfer using our PacketCodec and UdpSocket modules.
// It follows Stop-and-Wait, so each packet must get a matching reply first.
class Sender {
public:
    Sender(const std::string& inputFile, const std::string& receiverHost,
           uint16_t receiverPort);

    // Starts the HELLO, DATA, FIN transfer. Throws an error if it fails.
    void sendFile();

private:
    std::string inputFile;
    std::string receiverHost;
    uint16_t receiverPort;

    // Keep a fixed copy of the file so HELLO and DATA use the same file size.
    std::vector<uint8_t> readInputFile() const;

    // Choose one IPv4 address for the receiver and use it for this transfer.
    Endpoint findReceiver() const;

    // Each transfer needs its own nonzero session ID.
    static uint32_t makeSessionId();

    // Send the packet again if its correct ACK/FIN_ACK does not arrive in time.
    bool sendAndWait(UdpSocket& socket, const Endpoint& receiver,
                     const Packet& packet, PacketType replyType) const;
};

}
