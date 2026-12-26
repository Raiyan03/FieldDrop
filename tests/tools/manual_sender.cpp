#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "packet.h"
#include "udp_socket.h"

using namespace fielddrop;

// Checks whether the receiver returned the expected response.
bool checkResponse(UdpSocket& socket, PacketType expectedType,
                   uint32_t expectedSequence, uint32_t sessionId) {
  auto response = socket.receiveFrom(3000);

  if (!response.has_value()) {
    std::cerr << "Error: Timed out waiting for receiver.\n";
    return false;
  }

  // Verify that the response came from our receiver.
  if (response->sender.ip != "127.0.0.1" || response->sender.port != 43000) {
    std::cerr << "Error: Unexpected response endpoint.\n";
    return false;
  }

  // Decode the received packet.
  auto packet =
      PacketCodec::decodePacket(response->data.data(), response->data.size());

  if (!packet.has_value()) {
    std::cerr << "Error: Invalid response packet.\n";
    return false;
  }

  // Verify packet type, sequence number and session ID.
  if (packet->type != expectedType || packet->sequence != expectedSequence ||
      packet->sessionId != sessionId) {
    std::cerr << "Error: Unexpected response packet.\n";
    return false;
  }

  std::cout << "Received expected response: sequence " << expectedSequence
            << "\n";

  return true;
}

int main() {
  try {
    UdpSocket socket;

    Endpoint receiver{"127.0.0.1", 43000};

    // Use a nonzero Session ID.
    uint32_t sessionId = 0x12345678;

    // ------------------------------------------------
    // STEP 1: Send HELLO
    // ------------------------------------------------

    // Announce a file size of 3 bytes.
    Packet hello{PacketType::HELLO, sessionId, 0, {0x00, 0x00, 0x00, 0x03}};

    std::cout << "Sending HELLO...\n";

    socket.sendTo(PacketCodec::encodePacket(hello), receiver);

    if (!checkResponse(socket, PacketType::ACK, 0, sessionId)) {
      return 1;
    }

    // ------------------------------------------------
    // STEP 2: Send DATA
    // ------------------------------------------------

    Packet data{PacketType::DATA, sessionId, 1, {'A', 'B', 'C'}};

    std::cout << "Sending DATA...\n";

    socket.sendTo(PacketCodec::encodePacket(data), receiver);

    if (!checkResponse(socket, PacketType::ACK, 1, sessionId)) {
      return 1;
    }

    // ------------------------------------------------
    // STEP 3: Send FIN
    // ------------------------------------------------

    Packet fin{PacketType::FIN, sessionId, 2, {}};

    std::cout << "Sending FIN...\n";

    socket.sendTo(PacketCodec::encodePacket(fin), receiver);

    if (!checkResponse(socket, PacketType::FIN_ACK, 2, sessionId)) {
      return 1;
    }

    std::cout << "\nFile transfer test completed successfully!\n";

  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }

  return 0;
}
