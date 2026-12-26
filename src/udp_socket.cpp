
#include "udp_socket.h"

#include <sys/socket.h>
#include <unistd.h>
#include <stdexcept>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <poll.h>
#include <netdb.h>
#include <chrono>
#include <climits>

namespace fielddrop {

    // Constructor: Create an IPv4 UDP socket
    UdpSocket::UdpSocket() {
        socketFd = ::socket(AF_INET, SOCK_DGRAM, 0);

        if (socketFd == -1) {
            throw std::runtime_error(
                std::string("Failed to create UDP socket: ") +
                std::strerror(errno)
            );
        }
    }

    // Destructor: Automatically close the socket
    UdpSocket::~UdpSocket() {
        close();
    }

    // Close the socket
    void UdpSocket::close() {
        if (socketFd != -1) {
            ::close(socketFd);
            socketFd = -1;
        }
    }


    void UdpSocket::bind(uint16_t port) {

    // Validate the port number
        if (port == 0) {
            throw std::invalid_argument(
                "Port must be between 1 and 65535"
            );
        }

        // Create an IPv4 address structure
        sockaddr_in address{};

        // Use IPv4
        address.sin_family = AF_INET;

        // Convert port to network byte order
        address.sin_port = htons(port);

        // Listen on all local IPv4 interfaces
        address.sin_addr.s_addr = htonl(INADDR_ANY);

        // Bind the socket to the address and port
        if (::bind(
            socketFd,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)
            ) == -1) {

            throw std::runtime_error(
                std::string("Failed to bind UDP socket: ") +
                std::strerror(errno)
            );
        }
    }



void UdpSocket::sendTo(
    const std::vector<uint8_t>& data,
    const Endpoint& destination
) {
    // 1. Validate destination port
    if (destination.port == 0) {
        throw std::invalid_argument(
            "Destination port must be between 1 and 65535"
        );
    }

    // Configure hostname lookup
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    // Resolve hostname or IPv4 address
    addrinfo* result = nullptr;

    std::string port = std::to_string(destination.port);

    int status = ::getaddrinfo(
        destination.ip.c_str(),
        port.c_str(),
        &hints,
        &result
    );

    if (status != 0) {
        throw std::runtime_error(
            std::string("Address resolution failed: ") +
            ::gai_strerror(status)
        );
    }

    // Send using a resolved IPv4 address
    ssize_t bytesSent = -1;
    int sendError = 0;

    for (addrinfo* current = result;
         current != nullptr;
         current = current->ai_next) {


        do {
            bytesSent = ::sendto(
                socketFd,
                data.data(),
                data.size(),
                0,
                current->ai_addr,
                current->ai_addrlen
            );
        } while (bytesSent == -1 && errno == EINTR);

        if (bytesSent != -1) {
            break;
        }

        sendError = errno;

    }

    // Release hostname lookup memory
    ::freeaddrinfo(result);

    // Check sending result
    if (bytesSent == -1) {
        throw std::runtime_error(
            std::string("UDP send failed: ") +
            std::strerror(sendError)
        );
    }

    if (static_cast<size_t>(bytesSent) != data.size()) {
        throw std::runtime_error(
            "UDP datagram was not sent completely"
        );
    }
}




    std::optional<Datagram> UdpSocket::receiveFrom(
        int timeoutMs
    ) {
        // Check for closed socket
        if (socketFd == -1) {
            throw std::runtime_error(
                "Cannot receive: UDP socket is closed"
            );
        }
        // Validate timeout
        if (timeoutMs < 0) {
            throw std::invalid_argument("Invalid timeout");
        }

        // Set an absolute deadline
        using Clock = std::chrono::steady_clock;

        const auto deadline =
            Clock::now() + std::chrono::milliseconds(timeoutMs);

        // Prepare the receive buffer
        std::vector<uint8_t> buffer(65536);

        // Keep trying until data arrives or time expires
        while (true) {

            // Calculate time remaining
            const auto now = Clock::now();
            const auto remaining = deadline - now;

            int waitMs = 0;

            if (remaining > Clock::duration::zero()) {
                // Round up to avoid ending the wait too early
                const auto ms =
                    std::chrono::duration_cast<
                        std::chrono::milliseconds
                    >(remaining + std::chrono::milliseconds(1) -
                    Clock::duration(1));

                waitMs = ms.count() > INT_MAX
                    ? INT_MAX
                    : static_cast<int>(ms.count());
            }

            // Wait for incoming data
            pollfd descriptor{};
            descriptor.fd = socketFd;
            descriptor.events = POLLIN;

            int result = ::poll(&descriptor, 1, waitMs);

            if (result == -1) {
                if (errno == EINTR) {
                    // Interrupted: retry using remaining time
                    continue;
                }

                throw std::runtime_error(
                    std::string("UDP poll failed: ") +
                    std::strerror(errno)
                );
            }

            if (result == 0) {
                return std::nullopt;
            }

            if (!(descriptor.revents & POLLIN)) {
                throw std::runtime_error("UDP socket error");
            }

            // Prepare sender address
            sockaddr_in senderAddress{};
            socklen_t addressLength = sizeof(senderAddress);

            // Receive without blocking after poll
            ssize_t bytesReceived = ::recvfrom(
                socketFd,
                buffer.data(),
                buffer.size(),
                MSG_DONTWAIT,
                reinterpret_cast<sockaddr*>(&senderAddress),
                &addressLength
            );

            if (bytesReceived == -1) {
                if (errno == EINTR ||
                    errno == EAGAIN ||
                    errno == EWOULDBLOCK) {
                    // Retry without resetting the deadline
                    continue;
                }

                throw std::runtime_error(
                    std::string("UDP receive failed: ") +
                    std::strerror(errno)
                );
            }

            // Keep only the received bytes
            buffer.resize(static_cast<size_t>(bytesReceived));

            // Convert sender IP to text
            char ipBuffer[INET_ADDRSTRLEN];

            if (::inet_ntop(
                    AF_INET,
                    &senderAddress.sin_addr,
                    ipBuffer,
                    sizeof(ipBuffer)
                ) == nullptr) {
                throw std::runtime_error(
                    "Failed to convert sender IP address"
                );
            }

            // Convert sender port to host order
            uint16_t senderPort =
                ntohs(senderAddress.sin_port);

            // Return datagram and sender information
            return Datagram{
                std::move(buffer),
                Endpoint{ipBuffer, senderPort}
            };
        }
    }

}
