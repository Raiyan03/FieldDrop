
#include <gtest/gtest.h>

#include "packet.h"
#include "udp_socket.h"

using namespace fielddrop;

// This test verifies that the packet received is identical to teh packet sent
TEST(FieldDropIntegrationTest, SendAndReceiveDataPacket) {

    UdpSocket sender;
    UdpSocket receiver;

    receiver.bind(19005);

    Packet original{
        PacketType::DATA,
        0x01020304,
        1,
        {'A', 'B', 'C'}
    };

    auto encoded = PacketCodec::encodePacket(original);

    sender.sendTo(
        encoded,
        Endpoint{"127.0.0.1", 19005}
    );

    auto received = receiver.receiveFrom(500);

    ASSERT_TRUE(received.has_value());

    EXPECT_EQ(received->data, encoded);

    auto decoded = PacketCodec::decodePacket(
        received->data.data(),
        received->data.size()
    );

    ASSERT_TRUE(decoded.has_value());

    EXPECT_EQ(decoded->type, original.type);
    EXPECT_EQ(decoded->sessionId, original.sessionId);
    EXPECT_EQ(decoded->sequence, original.sequence);
    EXPECT_EQ(decoded->payload, original.payload);
}
