#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "packet.h"
#include "udp_socket.h"

using namespace fielddrop;

namespace fs = std::filesystem;

// -------------------------------------------------------------
// Helper: Send an ACK packet
// -------------------------------------------------------------

void sendAck(UdpSocket& socket, uint32_t sessionId, uint32_t sequence,
             const Endpoint& sender) {
  Packet ackPacket{PacketType::ACK, sessionId, sequence, {}};

  std::vector<uint8_t> encoded = PacketCodec::encodePacket(ackPacket);

  socket.sendTo(encoded, sender);
}

// -------------------------------------------------------------
// Helper: Send a FIN_ACK packet
// -------------------------------------------------------------

void sendFinAck(UdpSocket& socket, uint32_t sessionId, uint32_t sequence,
                const Endpoint& sender) {
  Packet finAckPacket{PacketType::FIN_ACK, sessionId, sequence, {}};

  std::vector<uint8_t> encoded = PacketCodec::encodePacket(finAckPacket);

  socket.sendTo(encoded, sender);
}

// -------------------------------------------------------------
// Helper: Check whether two endpoints match
// -------------------------------------------------------------

bool sameEndpoint(const Endpoint& a, const Endpoint& b) {
  return a.ip == b.ip && a.port == b.port;
}

// -------------------------------------------------------------
// Helper: Remove the temporary file
// -------------------------------------------------------------

void removeTemporaryFile(std::ofstream& outStream,
                         const std::string& tempFile) {
  if (outStream.is_open()) {
    outStream.close();
  }

  std::error_code ec;
  fs::remove(tempFile, ec);
}

// -------------------------------------------------------------
// Main
// -------------------------------------------------------------

int main(int argc, char* argv[]) {
  // ---------------------------------------------------------
  // 1. Validate command-line arguments
  // ---------------------------------------------------------

  if (argc != 3) {
    std::cerr << "Usage: " << argv[0] << " OUTPUT_FILE LISTEN_PORT\n";

    return 1;
  }

  std::string outputFile = argv[1];

  // Parse the port strictly.
  // Reject empty input, non-numeric input, and invalid ranges.

  errno = 0;
  char* endPointer = nullptr;

  long parsedPort = std::strtol(argv[2], &endPointer, 10);

  if (errno != 0 || endPointer == argv[2] || *endPointer != '\0' ||
      parsedPort < 1 || parsedPort > 65535) {
    std::cerr << "Error: Invalid port number.\n";
    return 1;
  }

  uint16_t port = static_cast<uint16_t>(parsedPort);

  // ---------------------------------------------------------
  // 2. Refuse to overwrite an existing output file
  // ---------------------------------------------------------

  std::error_code filesystemError;

  if (fs::exists(outputFile, filesystemError)) {
    std::cerr << "Error: Output file already exists: " << outputFile << "\n";

    return 1;
  }

  if (filesystemError) {
    std::cerr << "Error checking output file: " << filesystemError.message()
              << "\n";

    return 1;
  }

  // ---------------------------------------------------------
  // 3. Bind the UDP socket
  // ---------------------------------------------------------

  UdpSocket socket;

  try {
    socket.bind(port);
  } catch (const std::exception& e) {
    std::cerr << "Error binding socket: " << e.what() << "\n";

    return 1;
  }

  // ---------------------------------------------------------
  // 4. Prepare temporary output file
  // ---------------------------------------------------------

  std::string tempFile = outputFile + ".tmp";

  std::ofstream outStream;

  // ---------------------------------------------------------
  // 5. Session state variables
  // ---------------------------------------------------------

  bool sessionActive = false;

  uint32_t activeSessionId = 0;

  Endpoint activeSender{"", 0};

  uint32_t expectedSequence = 1;

  uint32_t totalFileSize = 0;

  uint32_t acceptedBytes = 0;

  uint32_t lastAcceptedPayloadLength = 0;

  std::cout << "FieldDrop Receiver listening on port " << port << "...\n";

  // ---------------------------------------------------------
  // PHASE 1: Wait for the initial HELLO packet
  //
  // ---------------------------------------------------------

  while (!sessionActive) {
    auto datagram = socket.receiveFrom(1000);

    if (!datagram) {
      continue;
    }

    auto packet =
        PacketCodec::decodePacket(datagram->data.data(), datagram->data.size());

    // Ignore malformed packets.

    if (!packet) {
      continue;
    }

    // Only accept a valid initial HELLO.

    if (packet->type != PacketType::HELLO || packet->sequence != 0 ||
        packet->sessionId == 0 || packet->payload.size() != 4) {
      continue;
    }

    // -----------------------------------------------------
    // Extract advertised file size (4-byte big-endian)
    // -----------------------------------------------------

    totalFileSize = (static_cast<uint32_t>(packet->payload[0]) << 24) |
                    (static_cast<uint32_t>(packet->payload[1]) << 16) |
                    (static_cast<uint32_t>(packet->payload[2]) << 8) |
                    static_cast<uint32_t>(packet->payload[3]);

    // Reject files larger than 256 KiB.

    if (totalFileSize > 262144) {
      continue;
    }

    // -----------------------------------------------------
    // Lock the active session
    // -----------------------------------------------------

    activeSessionId = packet->sessionId;

    activeSender = datagram->sender;

    sessionActive = true;

    // -----------------------------------------------------
    // Create the temporary output file
    // -----------------------------------------------------

    outStream.open(tempFile, std::ios::binary | std::ios::trunc);

    if (!outStream.is_open()) {
      std::cerr << "Error: Failed to create temporary file.\n";

      return 1;
    }

    // Acknowledge HELLO with ACK sequence 0.

    sendAck(socket, activeSessionId, 0, activeSender);

    std::cout << "HELLO accepted. Expected file size: " << totalFileSize
              << " bytes.\n";
  }

  // ---------------------------------------------------------
  // PHASE 2: DATA transfer
  //
  // Inactivity timeout: 15 seconds.
  // Only valid packets from the active peer/session reset it.
  // ---------------------------------------------------------

  auto lastValidPacketTime = std::chrono::steady_clock::now();

  while (true) {
    // Calculate the remaining inactivity time.

    auto now = std::chrono::steady_clock::now();

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - lastValidPacketTime);

    auto remaining = std::chrono::milliseconds(15000) - elapsed;

    // The session has been inactive for 15 seconds.

    if (remaining.count() <= 0) {
      std::cerr << "Error: Session timed out waiting for data.\n";

      removeTemporaryFile(outStream, tempFile);

      return 1;
    }

    // Wait only for the remaining timeout period.

    int timeoutMs = static_cast<int>(remaining.count());

    auto datagram = socket.receiveFrom(timeoutMs);

    if (!datagram) {
      std::cerr << "Error: Session timed out waiting for data.\n";

      removeTemporaryFile(outStream, tempFile);

      return 1;
    }

    // -----------------------------------------------------
    // Validate sender endpoint
    // -----------------------------------------------------

    if (!sameEndpoint(datagram->sender, activeSender)) {
      continue;
    }

    // -----------------------------------------------------
    // Decode packet and validate session ID
    // -----------------------------------------------------

    auto packet =
        PacketCodec::decodePacket(datagram->data.data(), datagram->data.size());

    if (!packet) {
      continue;
    }

    if (packet->sessionId != activeSessionId) {
      continue;
    }

    // -----------------------------------------------------
    // Handle repeated HELLO packets
    //
    // A matching HELLO must receive ACK 0 again.
    // It must not reset the transfer or erase received data.
    // -----------------------------------------------------

    if (packet->type == PacketType::HELLO) {
      if (packet->sequence == 0 && packet->payload.size() == 4) {
        uint32_t repeatedFileSize =
            (static_cast<uint32_t>(packet->payload[0]) << 24) |
            (static_cast<uint32_t>(packet->payload[1]) << 16) |
            (static_cast<uint32_t>(packet->payload[2]) << 8) |
            static_cast<uint32_t>(packet->payload[3]);

        if (repeatedFileSize == totalFileSize) {
          lastValidPacketTime = std::chrono::steady_clock::now();

          sendAck(socket, activeSessionId, 0, activeSender);
        }
      }

      continue;
    }

    // -----------------------------------------------------
    // Handle DATA packets
    // -----------------------------------------------------

    if (packet->type == PacketType::DATA) {
      // -------------------------------------------------
      // Case 1: Expected DATA packet
      // -------------------------------------------------

      if (packet->sequence == expectedSequence &&
          acceptedBytes < totalFileSize) {
        // Calculate the exact expected payload length.

        uint32_t expectedLength =
            std::min<uint32_t>(512, totalFileSize - acceptedBytes);

        // Reject DATA with an incorrect payload length.

        if (packet->payload.size() != expectedLength) {
          continue;
        }

        // Write the payload to the temporary file.

        outStream.write(reinterpret_cast<const char*>(packet->payload.data()),
                        static_cast<std::streamsize>(packet->payload.size()));

        // Check whether the write succeeded.

        if (!outStream) {
          std::cerr << "Error: Failed to write received data.\n";

          removeTemporaryFile(outStream, tempFile);

          return 1;
        }

        // Update transfer state.

        acceptedBytes += expectedLength;

        lastAcceptedPayloadLength = expectedLength;

        uint32_t acknowledgedSequence = packet->sequence;

        expectedSequence++;

        // This is a valid packet from the active sender.

        lastValidPacketTime = std::chrono::steady_clock::now();

        // Acknowledge the received DATA packet.

        sendAck(socket, activeSessionId, acknowledgedSequence, activeSender);

        std::cout << "Received DATA sequence " << acknowledgedSequence << " ("
                  << acceptedBytes << "/" << totalFileSize << " bytes).\n";
      }

      // -------------------------------------------------
      // Case 2: Duplicate DATA packet
      //
      // Resend ACK without writing the data again.
      // Also works after all file bytes are accepted.
      // -------------------------------------------------

      else if (expectedSequence > 1 &&
               packet->sequence == expectedSequence - 1 &&
               packet->payload.size() == lastAcceptedPayloadLength) {
        lastValidPacketTime = std::chrono::steady_clock::now();

        sendAck(socket, activeSessionId, packet->sequence, activeSender);
      }

      // Ignore all other DATA packets.

      continue;
    }

    // -----------------------------------------------------
    // Handle FIN packet
    // -----------------------------------------------------

    if (packet->type == PacketType::FIN) {
      // FIN is accepted only when:
      // 1. Its sequence equals the next expected sequence.
      // 2. All advertised file bytes have been received.
      // 3. Its payload is empty.

      if (packet->sequence == expectedSequence &&
          acceptedBytes == totalFileSize && packet->payload.empty()) {
        // -------------------------------------------------
        // Close and verify the temporary file
        // -------------------------------------------------

        outStream.close();

        if (outStream.fail()) {
          std::cerr << "Error: Failed to close temporary file.\n";

          removeTemporaryFile(outStream, tempFile);

          return 1;
        }

        // -------------------------------------------------
        // Ensure the destination still does not exist
        // -------------------------------------------------

        filesystemError.clear();

        if (fs::exists(outputFile, filesystemError)) {
          std::cerr << "Error: Output file already exists: " << outputFile
                    << "\n";

          removeTemporaryFile(outStream, tempFile);

          return 1;
        }

        if (filesystemError) {
          std::cerr << "Error checking output file: "
                    << filesystemError.message() << "\n";

          removeTemporaryFile(outStream, tempFile);

          return 1;
        }

        // -------------------------------------------------
        // Rename temporary file to final output file
        //
        // The completed file is only made available after
        // receiving a valid FIN and closing the temp file.
        // -------------------------------------------------

        try {
          fs::rename(tempFile, outputFile);
        } catch (const std::exception& e) {
          std::cerr << "Error renaming temporary file: " << e.what() << "\n";

          removeTemporaryFile(outStream, tempFile);

          return 1;
        }

        // -------------------------------------------------
        // Send FIN_ACK only after successful rename
        // -------------------------------------------------

        sendFinAck(socket, activeSessionId, packet->sequence, activeSender);

        std::cout << "FIN accepted. File successfully saved.\n";

        // Record the accepted FIN sequence.

        uint32_t finalFinSequence = packet->sequence;

        // -------------------------------------------------
        // PHASE 3: Duplicate FIN grace period
        //
        // -------------------------------------------------

        auto lastValidFinTime = std::chrono::steady_clock::now();

        while (true) {
          auto currentTime = std::chrono::steady_clock::now();

          auto graceElapsed =
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  currentTime - lastValidFinTime);

          auto graceRemaining = std::chrono::milliseconds(6000) - graceElapsed;

          // Grace period has expired.

          if (graceRemaining.count() <= 0) {
            break;
          }

          int graceTimeoutMs = static_cast<int>(graceRemaining.count());

          auto graceDatagram = socket.receiveFrom(graceTimeoutMs);

          if (!graceDatagram) {
            break;
          }

          // Only accept packets from the original sender.

          if (!sameEndpoint(graceDatagram->sender, activeSender)) {
            continue;
          }

          auto gracePacket = PacketCodec::decodePacket(
              graceDatagram->data.data(), graceDatagram->data.size());

          if (!gracePacket) {
            continue;
          }

          if (gracePacket->sessionId != activeSessionId) {
            continue;
          }

          // Only acknowledge a duplicate of the
          // original accepted FIN.

          if (gracePacket->type == PacketType::FIN &&
              gracePacket->sequence == finalFinSequence &&
              gracePacket->payload.empty()) {
            sendFinAck(socket, activeSessionId, finalFinSequence, activeSender);

            // Restart the grace period after a valid
            // duplicate FIN.

            lastValidFinTime = std::chrono::steady_clock::now();
          }
        }

        // -------------------------------------------------
        // Transfer completed successfully
        // -------------------------------------------------

        std::cout << "Transfer complete. Output saved to " << outputFile
                  << "\n";

        return 0;
      }
    }

    // Ignore all other packet types and unexpected packets.
  }

  return 0;
}