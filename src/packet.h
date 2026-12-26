
#pragma once

#include <cstdint>
#include <vector>
#include <optional>

namespace fielddrop {

    enum class PacketType : uint8_t {
        HELLO   = 1,
        DATA    = 2,
        ACK     = 3,
        FIN     = 4,
        FIN_ACK = 5
    };

    struct Packet {
        PacketType type;
        uint32_t sessionId;
        uint32_t sequence;
        std::vector<uint8_t> payload;
    };

    class PacketCodec {
    public:
        // Converts a Packet object into network bytes
        static std::vector<uint8_t> encodePacket(
            const Packet& packet
        );


        static std::optional<Packet> decodePacket(
            const uint8_t* data,
            size_t length
        );

    private:
        // Writes a 32-bit integer in network byte order
        static void writeUint32(
            std::vector<uint8_t>& buffer,
            uint32_t value
        );

        static void writeUint16(
            std::vector<uint8_t>& buffer,
            uint16_t value
        );

        static uint16_t readUint16(
            const uint8_t* data
        );

        static uint32_t readUint32(
            const uint8_t* data
        );

        static void validatePacket(
            const Packet& packet
        );
    };

}
