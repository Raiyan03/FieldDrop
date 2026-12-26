
#include <gtest/gtest.h>
#include "udp_socket.h"

using namespace fielddrop;

// Test 1: Successfully bind to a UDP port
TEST(UdpSocketTest, BindSuccessfully) {
    UdpSocket socket;

    EXPECT_NO_THROW(socket.bind(19000));
}

// Test 2: Reject port 0
TEST(UdpSocketTest, RejectInvalidPort) {
    UdpSocket socket;

    EXPECT_THROW(
        socket.bind(0),
        std::invalid_argument
    );
}

// Test 3: Two sockets cannot bind to the same port
TEST(UdpSocketTest, RejectDuplicatePort) {
    UdpSocket firstSocket;
    UdpSocket secondSocket;

    firstSocket.bind(19001);

    EXPECT_THROW(
        secondSocket.bind(19001),
        std::runtime_error
    );
}

// Test 4: A port becomes reusable after closing
TEST(UdpSocketTest, ReusePortAfterClose) {
    UdpSocket firstSocket;
    firstSocket.bind(19002);
    firstSocket.close();

    UdpSocket secondSocket;

    EXPECT_NO_THROW(secondSocket.bind(19002));
}


TEST(UdpSocketTest, SendAndReceiveData) {
    // Arrange: Create sender and receiver sockets
    UdpSocket sender;
    UdpSocket receiver;

    // Receiver listens on port 19003
    receiver.bind(19003);

    // Prepare three bytes to send
    std::vector<uint8_t> sentData = {'A', 'B', 'C'};

    // Act: Send the data to the receiver
    sender.sendTo(sentData, {"127.0.0.1", 19003});

    // Wait up to 500 ms for the datagram
    auto received = receiver.receiveFrom(500);

    // Assert: Verify reception
    ASSERT_TRUE(received.has_value());

    // Check that the bytes are identical
    EXPECT_EQ(received->data, sentData);

    // Check the sender's IP address
    EXPECT_EQ(received->sender.ip, "127.0.0.1");

    // Sender should have a valid source port
    EXPECT_NE(received->sender.port, 0);
}


TEST(UdpSocketTest, ReceiveTimeout) {
    UdpSocket receiver;
    receiver.bind(19004);

    // No sender transmits anything
    auto received = receiver.receiveFrom(100);

    // Should return nullopt after timeout
    EXPECT_FALSE(received.has_value());
}


TEST(UdpSocketTest, SendToLocalhostHostname) {
    UdpSocket sender;
    UdpSocket receiver;

    receiver.bind(19006);

    std::vector<uint8_t> data = {'H', 'e', 'l', 'l', 'o'};

    // Use hostname instead of numeric IPv4
    sender.sendTo(data, {"localhost", 19006});

    auto received = receiver.receiveFrom(500);

    ASSERT_TRUE(received.has_value());

    EXPECT_EQ(received->data, data);
    EXPECT_EQ(received->sender.ip, "127.0.0.1");
    EXPECT_NE(received->sender.port, 0);
}


TEST(UdpSocketTest, RejectNegativeTimeout) {
    UdpSocket socket;

    EXPECT_THROW(
        socket.receiveFrom(-1),
        std::invalid_argument
    );
}

TEST(UdpSocketTest, ZeroTimeoutReturnsImmediately) {
    UdpSocket receiver;
    receiver.bind(19007);

    auto received = receiver.receiveFrom(0);

    EXPECT_FALSE(received.has_value());
}


// Verifying that the socket rejects invalid destination addresses and ports
TEST(UdpSocketTest, RejectInvalidDestination) {
    UdpSocket sender;
    std::vector<uint8_t> data = {'A', 'B', 'C'};

    // Port 0 is not allowed
    EXPECT_THROW(
        sender.sendTo(data, {"127.0.0.1", 0}),
        std::invalid_argument
    );

    // Invalid hostname / IP address
    EXPECT_THROW(
        sender.sendTo(data, {"invalid..hostname", 9000}),
        std::runtime_error
    );
}



// Verifying that the socket rejects operations after being closed
TEST(UdpSocketTest, RejectOperationsAfterClose) {
    UdpSocket socket;
    socket.close();

    std::vector<uint8_t> data = {'A'};

    // Sending using a closed socket should fail
    EXPECT_THROW(
        socket.sendTo(data, {"127.0.0.1", 9000}),
        std::runtime_error
    );

    // Receiving using a closed socket should fail
    EXPECT_THROW(
        socket.receiveFrom(100),
        std::runtime_error
    );
}


// Verifying that the socket can receive a datagram with an empty payload
TEST(UdpSocketTest, ReceiveEmptyDatagram) {
    UdpSocket sender;
    UdpSocket receiver;

    receiver.bind(19008);

    // Send a datagram with an empty payload
    std::vector<uint8_t> emptyData;

    sender.sendTo(
        emptyData,
        {"127.0.0.1", 19008}
    );

    // Receive the datagram
    auto received = receiver.receiveFrom(500);

    ASSERT_TRUE(received.has_value());

    // A datagram arrived, but contains no bytes
    EXPECT_TRUE(received->data.empty());
    EXPECT_EQ(received->data.size(), 0u);

    // Sender information should still be available
    EXPECT_EQ(received->sender.ip, "127.0.0.1");
    EXPECT_NE(received->sender.port, 0);
}
