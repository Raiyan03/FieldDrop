SHELL = /bin/bash
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g -Isrc

# Libraries
LDLIBS = -lz
TEST_LIBS = -lgtest_main -lgtest -pthread

# Source files
PACKET_SRC = src/packet.cpp
UDP_SRC = src/udp_socket.cpp
SENDER_SRC = src/sender.cpp
RECEIVER_SRC = src/receiver.cpp

# Object files
PACKET_OBJ = packet.o
UDP_OBJ = udp_socket.o

# Default target: build Sender and Receiver
all: fielddrop-send fielddrop-recv

# Compile Packet module
packet.o: $(PACKET_SRC) src/packet.h
	$(CXX) $(CXXFLAGS) -c $(PACKET_SRC) -o $(PACKET_OBJ)

# Compile UDP Socket module
udp_socket.o: $(UDP_SRC) src/udp_socket.h
	$(CXX) $(CXXFLAGS) -c $(UDP_SRC) -o $(UDP_OBJ)

# Build Sender
fielddrop-send: $(SENDER_SRC) src/sender.h $(PACKET_OBJ) $(UDP_OBJ)
	$(CXX) $(CXXFLAGS) $(SENDER_SRC) $(PACKET_OBJ) $(UDP_OBJ) $(LDLIBS) -o fielddrop-send

# Build Receiver
fielddrop-recv: $(RECEIVER_SRC) $(PACKET_OBJ) $(UDP_OBJ)
	$(CXX) $(CXXFLAGS) $(RECEIVER_SRC) $(PACKET_OBJ) $(UDP_OBJ) $(LDLIBS) -o fielddrop-recv

# Build manual Sender for testing the Receiver
manual_sender: tests/tools/manual_sender.cpp $(PACKET_OBJ) $(UDP_OBJ)
	$(CXX) $(CXXFLAGS) tests/tools/manual_sender.cpp $(PACKET_OBJ) $(UDP_OBJ) $(LDLIBS) -o manual_sender

# Build Packet GoogleTests
test_packet: tests/unit/test_packet.cpp $(PACKET_OBJ)
	$(CXX) $(CXXFLAGS) tests/unit/test_packet.cpp $(PACKET_OBJ) -o test_packet $(LDLIBS) $(TEST_LIBS)

# Build UDP Socket GoogleTests
test_udp_socket: tests/unit/test_udp_socket.cpp $(UDP_OBJ)
	$(CXX) $(CXXFLAGS) tests/unit/test_udp_socket.cpp $(UDP_OBJ) -o test_udp_socket $(TEST_LIBS)

# Build Packet + UDP integration tests
test_integration: tests/integration/test_integration.cpp $(PACKET_OBJ) $(UDP_OBJ)
	$(CXX) $(CXXFLAGS) tests/integration/test_integration.cpp $(PACKET_OBJ) $(UDP_OBJ) -o test_integration $(LDLIBS) $(TEST_LIBS)

# Build ABC packet-vector checker
packet-vector-check: tests/tools/packet_vector_check.cpp $(PACKET_OBJ)
	$(CXX) $(CXXFLAGS) tests/tools/packet_vector_check.cpp $(PACKET_OBJ) $(LDLIBS) -o packet-vector-check

# Run ABC packet-vector checker and save output; preserve failure status
test_vectors: packet-vector-check
	./packet-vector-check | tee tests/packet_vector_output.txt; test $${PIPESTATUS[0]} -eq 0

# Run all GoogleTests
test: test_packet test_udp_socket test_integration
	./test_packet
	./test_udp_socket
	./test_integration

# Remove only generated object files and executables
clean:
	$(RM) $(PACKET_OBJ) $(UDP_OBJ)
	$(RM) fielddrop-send fielddrop-recv manual_sender packet-vector-check
	$(RM) test_packet test_udp_socket test_integration

.PHONY: all clean test test_vectors

# Run automated end-to-end network tests
test_network: all
	python3 tools/run_tests.py

# Run the complete verification suite
test_all: test test_vectors test_network

.PHONY: test_network test_all
