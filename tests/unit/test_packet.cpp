
#include <gtest/gtest.h>
#include <cstdint>
#include <vector>
#include <zlib.h>
#include "packet.h"

using namespace fielddrop;
void refreshCRC(std::vector<uint8_t>& bytes) {
    // Calculate CRC over the first 16 header bytes
    uLong crc = crc32(0, bytes.data(), 16);

    // Continue over the payload, if present
    if (bytes.size() > 20) {
        crc = crc32(
            crc,
            bytes.data() + 20,
            static_cast<uInt>(bytes.size() - 20)
        );
    }

    // Replace the stored CRC at offsets 16-19
    bytes[16] = static_cast<uint8_t>(crc >> 24);
    bytes[17] = static_cast<uint8_t>(crc >> 16);
    bytes[18] = static_cast<uint8_t>(crc >> 8);
    bytes[19] = static_cast<uint8_t>(crc);
}
// Verify DATA packet encoding against the official
// FieldDrop "ABC" test vector.
TEST(PacketCodecTest, EncodeDataABC) {

    // Arrange: Create the packet
    Packet packet{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    // Expected bytes from the specification
    const std::vector<uint8_t> expected = {
        0x46, 0x44, 0x01, 0x02,
        0x01, 0x02, 0x03, 0x04,
        0x00, 0x00, 0x00, 0x01,
        0x00, 0x03, 0x00, 0x00,
        0x4B, 0x5A, 0x87, 0x8C,
        0x41, 0x42, 0x43
    };

    // Act: Encode the packet
    const std::vector<uint8_t> actual =
        PacketCodec::encodePacket(packet);

    // Assert: Compare the entire encoded packet
    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.size(), 23u);
}


TEST(PacketCodecTest, EncodeHello) {
    // HELLO: Session ID 0x01020304, file size 3 bytes
    Packet packet{
        PacketType::HELLO,
        0x01020304,
        0,
        {0x00, 0x00, 0x00, 0x03}
    };

    const std::vector<uint8_t> expected = {
        0x46, 0x44, 0x01, 0x01,
        0x01, 0x02, 0x03, 0x04,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x04, 0x00, 0x00,
        0xA5, 0xEA, 0x20, 0xC2,
        0x00, 0x00, 0x00, 0x03
    };

    const auto actual = PacketCodec::encodePacket(packet);

    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.size(), 24u);
}

TEST(PacketCodecTest, EncodeAck) {
    // ACK for DATA sequence 1
    Packet packet{
        PacketType::ACK,
        0x01020304,
        1,
        {}
    };

    const std::vector<uint8_t> expected = {
        0x46, 0x44, 0x01, 0x03,
        0x01, 0x02, 0x03, 0x04,
        0x00, 0x00, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x00,
        0xB9, 0x64, 0x71, 0xFC
    };

    const auto actual = PacketCodec::encodePacket(packet);

    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.size(), 20u);
}

TEST(PacketCodecTest, EncodeFin) {
    // FIN after DATA sequence 1
    Packet packet{
        PacketType::FIN,
        0x01020304,
        2,
        {}
    };

    const std::vector<uint8_t> expected = {
        0x46, 0x44, 0x01, 0x04,
        0x01, 0x02, 0x03, 0x04,
        0x00, 0x00, 0x00, 0x02,
        0x00, 0x00, 0x00, 0x00,
        0x83, 0xB7, 0x0D, 0x74
    };

    const auto actual = PacketCodec::encodePacket(packet);

    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.size(), 20u);
}

TEST(PacketCodecTest, EncodeFinAck) {
    // FIN_ACK acknowledging FIN sequence 2
    Packet packet{
        PacketType::FIN_ACK,
        0x01020304,
        2,
        {}
    };

    const std::vector<uint8_t> expected = {
        0x46, 0x44, 0x01, 0x05,
        0x01, 0x02, 0x03, 0x04,
        0x00, 0x00, 0x00, 0x02,
        0x00, 0x00, 0x00, 0x00,
        0x5E, 0x21, 0xD4, 0xF1
    };

    const auto actual = PacketCodec::encodePacket(packet);

    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.size(), 20u);
}


TEST(PacketCodecTest, DecodeDataABC) {
    Packet original{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    auto bytes = PacketCodec::encodePacket(original);

    auto decoded = PacketCodec::decodePacket(
        bytes.data(),
        bytes.size()
    );

    ASSERT_TRUE(decoded.has_value());

    EXPECT_EQ(decoded->type, original.type);
    EXPECT_EQ(decoded->sessionId, original.sessionId);
    EXPECT_EQ(decoded->sequence, original.sequence);
    EXPECT_EQ(decoded->payload, original.payload);
}

TEST(PacketCodecTest, RejectInvalidMagic) {
    Packet packet{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes[0] = 0x00;  // Corrupt magic number

    auto decoded = PacketCodec::decodePacket(
        bytes.data(),
        bytes.size()
    );

    EXPECT_FALSE(decoded.has_value());
}

TEST(PacketCodecTest, RejectCorruptedPayload) {
    Packet packet{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes[20] = 'X';  // Modify payload without CRC update

    auto decoded = PacketCodec::decodePacket(
        bytes.data(),
        bytes.size()
    );

    EXPECT_FALSE(decoded.has_value());
}

TEST(PacketCodecTest, RejectTruncatedPacket) {
    Packet packet{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes.pop_back();  // Remove the last payload byte

    auto decoded = PacketCodec::decodePacket(
        bytes.data(),
        bytes.size()
    );

    EXPECT_FALSE(decoded.has_value());
}

TEST(PacketCodecTest, DecodeAckWithEmptyPayload) {
    Packet packet{
        PacketType::ACK,
        0x01020304,
        1,
        {}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    auto decoded = PacketCodec::decodePacket(
        bytes.data(),
        bytes.size()
    );

    ASSERT_TRUE(decoded.has_value());

    EXPECT_EQ(decoded->type, PacketType::ACK);
    EXPECT_EQ(decoded->sequence, 1u);
    EXPECT_TRUE(decoded->payload.empty());
}


TEST(PacketCodecTest, DecodeRejectsNullPointer) {
    auto result = PacketCodec::decodePacket(nullptr, 20);

    EXPECT_FALSE(result.has_value());
}

TEST(PacketCodecTest, DecodeRejectsShortHeader) {
    std::vector<uint8_t> bytes(19, 0);

    auto result = PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    );

    EXPECT_FALSE(result.has_value());
}

TEST(PacketCodecTest, DecodeRejectsInvalidVersion) {
    Packet packet{
        PacketType::ACK, 0x01020304, 1, {}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes[2] = 2;  // Version must be 1

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsTruncatedPayload) {
    Packet packet{
        PacketType::DATA, 0x01020304, 1, {'A', 'B', 'C'}
    };

    auto bytes = PacketCodec::encodePacket(packet);
    bytes.pop_back();

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsExtraBytes) {
    Packet packet{
        PacketType::ACK, 0x01020304, 1, {}
    };

    auto bytes = PacketCodec::encodePacket(packet);
    bytes.push_back(0xAA);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsNonzeroReserved) {
    Packet packet{
        PacketType::ACK, 0x01020304, 1, {}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes[14] = 1;  // Reserved must be zero

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsCorruptedCRC) {
    Packet packet{
        PacketType::ACK, 0x01020304, 1, {}
    };

    auto bytes = PacketCodec::encodePacket(packet);

    bytes[16] ^= 0x01;  // Flip one CRC bit

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}


TEST(PacketCodecTest, DecodeRejectsInvalidType) {
    Packet packet{PacketType::ACK, 0x01020304, 1, {}};
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[3] = 9;  // Only packet types 1-5 exist
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsZeroSessionId) {
    Packet packet{PacketType::ACK, 0x01020304, 1, {}};
    auto bytes = PacketCodec::encodePacket(packet);

    // Session ID occupies bytes 4-7
    bytes[4] = 0;
    bytes[5] = 0;
    bytes[6] = 0;
    bytes[7] = 0;
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsIncorrectLength) {
    Packet packet{
        PacketType::DATA, 0x01020304, 1, {'A', 'B', 'C'}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[13] = 2;  // Claims 2 bytes, actually contains 3
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsDataSequenceZero) {
    Packet packet{
        PacketType::DATA, 0x01020304, 1, {'A'}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    // Sequence number occupies bytes 8-11
    bytes[8] = 0;
    bytes[9] = 0;
    bytes[10] = 0;
    bytes[11] = 0;
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsEmptyData) {
    Packet packet{PacketType::ACK, 0x01020304, 1, {}};
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[3] = 2;  // Change ACK to DATA, but no payload
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsAckWithPayload) {
    Packet packet{
        PacketType::DATA, 0x01020304, 1, {'A'}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[3] = 3;  // Change DATA to ACK
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsInvalidHelloSequence) {
    Packet packet{
        PacketType::HELLO,
        0x01020304,
        0,
        {0, 0, 0, 3}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[11] = 1;  // HELLO sequence must be 0
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsOversizedFileHello) {
    Packet packet{
        PacketType::HELLO,
        0x01020304,
        0,
        {0, 0, 0, 3}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    // 0x00040001 = 262145 bytes, exceeding 256 KiB
    bytes[20] = 0x00;
    bytes[21] = 0x04;
    bytes[22] = 0x00;
    bytes[23] = 0x01;
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}

TEST(PacketCodecTest, DecodeRejectsFinWithPayload) {
    Packet packet{
        PacketType::DATA, 0x01020304, 2, {'A'}
    };
    auto bytes = PacketCodec::encodePacket(packet);

    bytes[3] = 4;  // FIN cannot contain a payload
    refreshCRC(bytes);

    EXPECT_FALSE(PacketCodec::decodePacket(
        bytes.data(), bytes.size()
    ).has_value());
}
