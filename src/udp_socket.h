#pragma once

#include <cstdint>
#include <vector>
#include <optional>
#include <string>

namespace fielddrop {
    struct Endpoint {
        std::string ip;
        uint16_t port;
    };

    struct Datagram {
        std::vector<uint8_t> data;
        Endpoint sender;
    };

    class UdpSocket {
        public:
            UdpSocket();
            ~UdpSocket();

            // For preventing accidental socket copying
            UdpSocket(const UdpSocket&) = delete;
            UdpSocket& operator=(const UdpSocket&) = delete;

            void sendTo(
                const std::vector<uint8_t>& data,
                const Endpoint& destination
            );

            std::optional<Datagram> receiveFrom(
                int timeoutMs
            );

            void close();

            void bind(uint16_t port);
        private:
            int socketFd;
    };
}