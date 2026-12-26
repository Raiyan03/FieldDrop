#include "packet.h"
#include <stdexcept>
#include <zlib.h>

namespace fielddrop{

    void PacketCodec::validatePacket(
        const Packet& packet
    ) {

        uint8_t type = static_cast<uint8_t>(packet.type);

        if (type < 1 || type > 5) {
            throw std::invalid_argument("Invalid packet type");
        }

        if (packet.sessionId == 0) {
            throw std::invalid_argument("Session ID cannot be zero");
        }

        if (packet.payload.size() > 512) {
            throw std::invalid_argument("Payload exceeds 512 bytes");
        }

        switch (packet.type) {
            case PacketType::HELLO:
                if (packet.sequence != 0 || packet.payload.size() != 4) {
                    throw std::invalid_argument("Invalid HELLO packet");
                }

                if (readUint32(packet.payload.data()) > 262144) {
                    throw std::invalid_argument("File size exceeds 256 KiB");
                }
                break;

            case PacketType::DATA:
                if (packet.sequence == 0 || packet.payload.empty()) {
                    throw std::invalid_argument("Invalid DATA packet");
                }
                break;

            case PacketType::ACK:
                if (!packet.payload.empty()) {
                    throw std::invalid_argument("Invalid ACK packet");
                }
                break;

            case PacketType::FIN:
            case PacketType::FIN_ACK:
                if (packet.sequence == 0 || !packet.payload.empty()) {
                    throw std::invalid_argument("Invalid FIN packet");
            }
            break;
    }}

    void PacketCodec::writeUint32(
        std::vector<uint8_t>& buffer,
        uint32_t value
    ) {
        buffer.push_back((value >> 24) & 0xFF);
        buffer.push_back((value >> 16) & 0xFF);
        buffer.push_back((value >> 8) & 0xFF);
        buffer.push_back(value & 0xFF);
    }

    void PacketCodec::writeUint16(
        std::vector<uint8_t>& buffer,
        uint16_t value
    ) {
        buffer.push_back((value >> 8) & 0xFF);
        buffer.push_back(value & 0xFF);
    }

    std::vector<uint8_t> PacketCodec::encodePacket(
        const Packet& packet
    ) {
        std::vector<uint8_t> buffer;

        if (packet.payload.size() > 512) {
            throw std::invalid_argument("Payload exceeds 512 bytes");
        }
        writeUint16(buffer, 0x4644);

        // Byte 2: Protocol version
        buffer.push_back(1);

        // Byte 3: Packet type
        buffer.push_back(
            static_cast<uint8_t>(packet.type)
        );

        // Bytes 4-7: Session ID
        writeUint32(buffer, packet.sessionId);

        // Bytes 8-11: Sequence number
        writeUint32(buffer, packet.sequence);

        // Bytes 12-13: Payload length
        writeUint16(
            buffer,
            static_cast<uint16_t>(packet.payload.size())
        );

        // Bytes 14-15: Reserved
        writeUint16(buffer, 0);

        uLong crc = crc32(
            0,
            buffer.data(),
            static_cast<uInt>(buffer.size())
        );

        if (!packet.payload.empty()) {
            crc = crc32(
                crc,
                packet.payload.data(),
                static_cast<uInt>(packet.payload.size())
            );
        }

        // Append CRC to the end of the buffer
        writeUint32(buffer, static_cast<uint32_t>(crc));

        buffer.insert(
            buffer.end(),
            packet.payload.begin(),
            packet.payload.end()
        );

        return buffer;
    }

    uint16_t PacketCodec::readUint16(
        const uint8_t* data
    ) {
        return (static_cast<uint16_t>(data[0]) << 8) |
            static_cast<uint16_t>(data[1]);
    }

    uint32_t PacketCodec::readUint32(
        const uint8_t* data
    ) {
        return (static_cast<uint32_t>(data[0]) << 24) |
            (static_cast<uint32_t>(data[1]) << 16) |
            (static_cast<uint32_t>(data[2]) << 8) |
            static_cast<uint32_t>(data[3]);
    }

    // Convert received bytes into packets

    std::optional<Packet> PacketCodec::decodePacket(
        const uint8_t* data,
        size_t length
    ) {
        //Check buffer size and pointer
        if (data == nullptr || length < 20 || length > 532) {
            return std::nullopt;
        }

        //Check magic and version
        if (readUint16(data) != 0x4644 || data[2] != 1) {
            return std::nullopt;
        }

        //Read header fields
        uint8_t typeValue = data[3];
        uint32_t sessionId = readUint32(data + 4);
        uint32_t sequence = readUint32(data + 8);
        uint16_t payloadLength = readUint16(data + 12);
        uint16_t reserved = readUint16(data + 14);
        uint32_t receivedCRC = readUint32(data + 16);

        // Valdate raw buffer structure
        if (reserved != 0 ||
            payloadLength > 512 ||
            length != static_cast<size_t>(20) + payloadLength) {
            return std::nullopt;
        }

        // Veify CRC-32
        uLong calculatedCRC = crc32(0, data, 16);

        if (payloadLength > 0) {
            calculatedCRC = crc32(
                calculatedCRC,
                data + 20,
                payloadLength
            );
        }

        if (static_cast<uint32_t>(calculatedCRC) != receivedCRC) {
            return std::nullopt;
        }

        //Extract payload
        std::vector<uint8_t> payload(
            data + 20,
            data + length
        );

        // Construct Packet
        Packet packet{
            static_cast<PacketType>(typeValue),
            sessionId,
            sequence,
            std::move(payload)
        };

        //Validate packet rules
        try {
            validatePacket(packet);
        } catch (const std::invalid_argument&) {
            return std::nullopt;
        }

        return packet;
    }

} // namespace fielddrop
