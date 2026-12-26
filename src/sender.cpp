#include "sender.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>

namespace fielddrop {

Sender::Sender(const std::string& inputFile, const std::string& receiverHost,
               uint16_t receiverPort)
    : inputFile(inputFile), receiverHost(receiverHost),
      receiverPort(receiverPort) {}

std::vector<uint8_t> Sender::readInputFile() const {
    // Read everything before sending HELLO so the file size cannot change mid-transfer.
    std::ifstream file(inputFile, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open input file: " + inputFile);
    }

    const std::streampos endPosition = file.tellg();
    if (endPosition < 0) {
        throw std::runtime_error("Cannot read input file size");
    }

    if (endPosition > 262144) {
        throw std::runtime_error("Input file is larger than 262144 bytes");
    }

    std::vector<uint8_t> fileData(static_cast<size_t>(endPosition));
    file.seekg(0, std::ios::beg);
    if (!file) {
        throw std::runtime_error("Cannot seek to start of input file");
    }

    if (!fileData.empty()) {
        file.read(reinterpret_cast<char*>(fileData.data()),
                  static_cast<std::streamsize>(fileData.size()));
        if (!file) {
            throw std::runtime_error("Cannot read complete input file");
        }
    }

    return fileData;
}

Endpoint Sender::findReceiver() const {
    // The networking lab uses getaddrinfo() to look up an IPv4 address.
    // We pick one address here instead of looking it up again for every DATA packet.
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    addrinfo* results = nullptr;
    const int status = ::getaddrinfo(receiverHost.c_str(), nullptr, &hints, &results);
    if (status != 0) {
        throw std::runtime_error(std::string("Cannot resolve receiver: ") +
                                 ::gai_strerror(status));
    }

    char ip[INET_ADDRSTRLEN]{};
    bool found = false;
    for (addrinfo* current = results; current != nullptr;
         current = current->ai_next) {
        if (current->ai_family != AF_INET || current->ai_addr == nullptr) {
            continue;
        }

        const auto* address = reinterpret_cast<const sockaddr_in*>(current->ai_addr);
        if (::inet_ntop(AF_INET, &address->sin_addr, ip, sizeof(ip)) != nullptr) {
            found = true;
            break;
        }
    }
    ::freeaddrinfo(results);

    if (!found) {
        throw std::runtime_error("Receiver has no usable IPv4 address");
    }

    return Endpoint{ip, receiverPort};
}

uint32_t Sender::makeSessionId() {
    // A new nonzero session ID lets the receiver know which transfer packets belong to.
    std::random_device device;
    std::mt19937 generator(device());
    std::uniform_int_distribution<uint32_t> ids(
        1, std::numeric_limits<uint32_t>::max());
    return ids(generator);
}

bool Sender::sendAndWait(UdpSocket& socket, const Endpoint& receiver,
                         const Packet& packet, PacketType replyType) const {
    // PacketCodec gives us the 20-byte header, network byte order and CRC.
    const std::vector<uint8_t> bytes = PacketCodec::encodePacket(packet);
    using Clock = std::chrono::steady_clock;

    // Stop-and-Wait: up to 10 transmissions, 500 ms for the reply each time.
    for (int attempt = 1; attempt <= 10; ++attempt) {
        socket.sendTo(bytes, receiver);
        const auto deadline = Clock::now() + std::chrono::milliseconds(500);

        while (Clock::now() < deadline) {
            const auto remaining = deadline - Clock::now();
            const int waitMs = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    remaining + std::chrono::milliseconds(1) - Clock::duration(1)
                ).count());

            auto datagram = socket.receiveFrom(waitMs);
            if (!datagram) {
                break;
            }

            // Only accept a reply from the receiver we chose at the start.
            if (datagram->sender.ip != receiver.ip ||
                datagram->sender.port != receiver.port) {
                continue;
            }

            auto reply = PacketCodec::decodePacket(datagram->data.data(),
                        datagram->data.size());
            if (!reply) {
                continue;
            }

            // Wrong session, type or sequence cannot acknowledge this packet.
            if (reply->sessionId == packet.sessionId &&
                reply->type == replyType &&
                reply->sequence == packet.sequence) {
                return true;
            }
        }

        std::cerr << "No matching reply for sequence " << packet.sequence
                  << " (attempt " << attempt << "/10)\n";
    }

    return false;
}

void Sender::sendFile() {
    // These checks happen before the first UDP packet leaves our sender.
    const std::vector<uint8_t> fileData = readInputFile();
    const Endpoint receiver = findReceiver();
    UdpSocket socket; // The same socket/source port is used for the full transfer.

    const uint32_t sessionId = makeSessionId();
    const uint32_t fileSize = static_cast<uint32_t>(fileData.size());

    // HELLO announces the full file size as four big-endian bytes.
    const std::vector<uint8_t> sizeBytes = {
        static_cast<uint8_t>((fileSize >> 24) & 0xFF),
        static_cast<uint8_t>((fileSize >> 16) & 0xFF),
        static_cast<uint8_t>((fileSize >> 8) & 0xFF),
        static_cast<uint8_t>(fileSize & 0xFF)
    };
    const Packet hello{PacketType::HELLO, sessionId, 0, sizeBytes};
    if (!sendAndWait(socket, receiver, hello, PacketType::ACK)) {
        throw std::runtime_error("HELLO was not acknowledged");
    }
    std::cout << "HELLO acknowledged. Sending " << fileSize << " bytes.\n";

    // Only move to the next 512-byte DATA chunk after getting its matching ACK.
    uint32_t sequence = 1;

    // Reuse the DATA packet and its payload buffer.
    Packet data{PacketType::DATA, sessionId, 0, {}};
    data.payload.reserve(512);

    for (size_t offset = 0; offset < fileData.size(); offset += 512) {
        const size_t chunkSize = std::min<size_t>(512, fileData.size() - offset);

        data.sequence = sequence;
        data.payload.assign(fileData.begin() + offset,
                            fileData.begin() + offset + chunkSize);

        if (!sendAndWait(socket, receiver, data, PacketType::ACK)) {
            throw std::runtime_error("DATA was not acknowledged at sequence " +
                                     std::to_string(sequence));
        }
        std::cout << "DATA " << sequence << " acknowledged ("
                  << (offset + chunkSize) << "/" << fileSize << " bytes).\n";
        ++sequence;
    }

    // FIN tells the receiver all data has been acknowledged.
    // For an empty file, no DATA is sent and FIN has sequence 1.
    const Packet fin{PacketType::FIN, sessionId, sequence, {}};
    if (!sendAndWait(socket, receiver, fin, PacketType::FIN_ACK)) {
        throw std::runtime_error("FIN was not acknowledged");
    }

    // We only report success when the receiver replies with the matching FIN_ACK.
    std::cout << "Transfer complete. FIN_ACK received.\n";
}

} // namespace fielddrop

namespace {

bool readPort(const char* text, uint16_t& port) {
    errno = 0;
    char* end = nullptr;
    const long number = std::strtol(text, &end, 10);

    if (errno != 0 || end == text || *end != '\0' ||
        number < 1 || number > 65535) {
        return false;
    }

    port = static_cast<uint16_t>(number);
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0]
                  << " INPUT_FILE RECEIVER_HOST RECEIVER_PORT\n";
        return 1;
    }

    uint16_t port = 0;
    if (!readPort(argv[3], port)) {
        std::cerr << "Error: Invalid receiver port.\n";
        return 1;
    }

    try {
        fielddrop::Sender sender(argv[1], argv[2], port);
        sender.sendFile();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
}
