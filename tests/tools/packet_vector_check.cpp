
#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include "packet.h"

using namespace fielddrop;

struct VectorTest {
    std::string name;
    Packet packet;
    std::vector<uint8_t> expected;
};

void printHex(const std::vector<uint8_t>& bytes) {
    for (uint8_t byte : bytes) {
        std::cout << std::hex << std::setfill('0')
                  << std::setw(2) << static_cast<int>(byte) << " ";
    }
    std::cout << std::dec << "\n";
}

int main() {
    const uint32_t sessionId = 0x01020304;

    std::vector<VectorTest> tests = {
        {"HELLO", {PacketType::HELLO, sessionId, 0, {0, 0, 0, 3}},
         {0x46, 0x44, 0x01, 0x01, 0x01, 0x02, 0x03, 0x04,
          0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
          0xA5, 0xEA, 0x20, 0xC2, 0x00, 0x00, 0x00, 0x03}},

        {"DATA (ABC)", {PacketType::DATA, sessionId, 1, {'A', 'B', 'C'}},
         {0x46, 0x44, 0x01, 0x02, 0x01, 0x02, 0x03, 0x04,
          0x00, 0x00, 0x00, 0x01, 0x00, 0x03, 0x00, 0x00,
          0x4B, 0x5A, 0x87, 0x8C, 0x41, 0x42, 0x43}},

        {"ACK", {PacketType::ACK, sessionId, 1, {}},
         {0x46, 0x44, 0x01, 0x03, 0x01, 0x02, 0x03, 0x04,
          0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
          0xB9, 0x64, 0x71, 0xFC}},

        {"FIN", {PacketType::FIN, sessionId, 2, {}},
         {0x46, 0x44, 0x01, 0x04, 0x01, 0x02, 0x03, 0x04,
          0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
          0x83, 0xB7, 0x0D, 0x74}},

        {"FIN_ACK", {PacketType::FIN_ACK, sessionId, 2, {}},
         {0x46, 0x44, 0x01, 0x05, 0x01, 0x02, 0x03, 0x04,
          0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
          0x5E, 0x21, 0xD4, 0xF1}}
    };

    bool allPassed = true;

    for (const auto& test : tests) {
        auto actual = PacketCodec::encodePacket(test.packet);

        bool bytesMatch = actual == test.expected;
        bool crcMatch =
            actual.size() >= 20 &&
            test.expected.size() >= 20 &&
            std::equal(actual.begin() + 16, actual.begin() + 20,
                       test.expected.begin() + 16);

        std::cout << "\n=== " << test.name << " ===\n";
        std::cout << "Expected bytes: ";
        printHex(test.expected);
        std::cout << "Actual bytes:   ";
        printHex(actual);

        std::cout << "Byte comparison: "
                  << (bytesMatch ? "MATCH" : "MISMATCH") << "\n";
        std::cout << "CRC-32 comparison: "
                  << (crcMatch ? "MATCH" : "MISMATCH") << "\n";
        std::cout << "Result: "
                  << (bytesMatch && crcMatch ? "PASS" : "FAIL") << "\n";

        if (!bytesMatch || !crcMatch) {
            allPassed = false;
        }
    }

    std::cout << "\nOVERALL: " << (allPassed ? "PASS" : "FAIL") << "\n";
    return allPassed ? 0 : 1;
}
