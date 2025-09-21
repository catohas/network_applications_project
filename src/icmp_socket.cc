/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.cc
 * Desc: ICMP wrapper around the socket API with useful utility methods
*/

#include <iostream>
#include <fstream>
#include <vector>
#include <format>
#include <chrono>
#include <cstring>
#include <cerrno>

#include <unistd.h>
#include <arpa/inet.h>

#include "resolve.hpp"
#include "logger.hpp"
#include "icmp_socket.hpp"

ICMPSocket::ICMPSocket(const std::string& hostname) : m_sockfd{ -1 }, m_sequence_num{ 1 }
{
    this->resolve_hostname(hostname);

    if (m_sockaddr.ss_family == AF_INET) {
        LOG_INFO("Trying to create AF_INET socket");
        m_sockfd = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
        auto *sockaddr_v4{ reinterpret_cast<sockaddr_in*>(&m_sockaddr) };
        sockaddr_v4->sin_port = htons(0);
        
    }
    else if (m_sockaddr.ss_family == AF_INET6) {
        LOG_INFO("Trying to create AF_INET6 socket");
        m_sockfd = ::socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
        auto *sockaddr_v6{ reinterpret_cast<sockaddr_in6*>(&m_sockaddr) };
        sockaddr_v6->sin6_port = htons(0);
    }
    else {
        std::cerr << "IP version not defined while creating ICMP socket\n";
        exit(EXIT_FAILURE);
    }

    if (m_sockfd == -1) {
        std::cerr << "Failed to create socket (raw socket requires root)\n";
        exit(EXIT_FAILURE);
    }
    
    LOG_INFO(std::format("Created socket, sockfd: {}", m_sockfd));
}

/*
 uint16_t icmp_checksum(const void *buf, size_t len) {
    const uint16_t *data = buf;
    uint32_t sum = 0;
    while (len > 1) {
        sum += *data++;
        len -= 2;
    }
    if (len == 1) { // odd byte
        sum += *(const uint8_t *)data;
    }
    // fold 32-bit sum to 16 bits
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)~sum;
}
*/

[[nodiscard]] uint16_t ICMPSocket::calculate_v4_checksum(const struct PingPacket& packet)
{
    auto *view{ reinterpret_cast<const unsigned short *>(&packet) };
    auto size{ sizeof(struct PingPacket) };

    uint32_t sum{ 0 };
    for (; size > 1; size -= 2) {
        sum += *view++;
    }
    
    if (size == 1) {
        sum += *(unsigned char *)view;
    }
    
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    
    return static_cast<uint16_t>(~sum);
}

[[nodiscard]] struct PingPacket ICMPSocket::build_icmp_packet() noexcept
{
    struct PingPacket icmp_packet{};
    icmp_packet.header.type = ICMP_ECHO;
    icmp_packet.header.un.echo.id = static_cast<uint16_t>(getpid());
    icmp_packet.header.un.echo.sequence = htons(m_sequence_num);

    for (std::size_t i{ 0 }; i < icmp_payload_size; ++i) {
        icmp_packet.payload[i] = static_cast<std::byte>('0' + i);
    }
    
    icmp_packet.header.checksum = calculate_v4_checksum(icmp_packet);
    return icmp_packet;
}

/*
void dump_to_file(const std::string& filename, const void *data, std::size_t size) {
    std::ofstream file(filename, std::ios::out | std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + filename);
    }

    file.write(reinterpret_cast<const char*>(data), size);
    if (!file) {
        throw std::runtime_error("Failed to write data to file");
    }
    
}
*/

void ICMPSocket::send(const void *data, const std::size_t size) const
{
    const ssize_t result{ ::sendto(m_sockfd, data, size, 0, (sockaddr*)&m_sockaddr, sizeof(m_sockaddr)) };
    if (result == -1) {
        perror("::sendto() failed");
        throw std::runtime_error(std::format("failed to send packet to address: '{}'", m_name));
    }
    else {
        LOG_INFO(std::format("Sent {} bytes to {}", result, m_name));
        //dump_to_file("sent_data.bin", data, size);
        //LOG_INFO(std::format("dumped {} bytes to file {}", size, "sent_data.bin"));
    }
}

[[nodiscard]] std::vector<std::byte> ICMPSocket::receive(const std::size_t bytes)
{
    m_receive_buffer.resize(bytes);
    const ssize_t bytes_received{ recvfrom(m_sockfd, m_receive_buffer.data(), m_receive_buffer.size(), 0, nullptr, nullptr) };
    if (bytes_received <= 0) {
        return {};
    }
    m_receive_buffer.resize(static_cast<std::size_t>(bytes_received));
    return m_receive_buffer;
}

[[nodiscard]] bool ICMPSocket::check_reply_id(const PingPacket& sent, const PingPacket& received, const int expected_id)
{
    if (received.header.type != ICMP_ECHOREPLY) {
        return false;    
    }
    else if (received.header.code != 0) {
        return false;
    }
    else if (received.header.un.echo.id != expected_id) {
        return false;
    }
    else if (std::memcmp(&sent.payload[0], &received.payload[0], icmp_payload_size) != 0) {
        return false;
    }
    return true;
}

void ICMPSocket::ping(const std::string_view address)
{

    using namespace std::chrono_literals;
    constexpr std::chrono::milliseconds timeout{ 2500ms };
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    
    /*const int ttl{ 64 }; 
    if (setsockopt(m_sockfd, SOL_IP, IP_TTL, &ttl, sizeof(ttl)) == -1) {
        std::cerr << "Failed to set socket TTL option\n";
        exit(EXIT_FAILURE);
    }*/

    int val{ IP_PMTUDISC_DONT };
    if (setsockopt(m_sockfd, IPPROTO_IP, IP_MTU_DISCOVER, &val, sizeof(val)) == -1) {
        std::cerr << "Failed to set socket fragmentation option\n";
        exit(EXIT_FAILURE);
    }

    constexpr int total_ms{ timeout.count() };
    constexpr int seconds{ total_ms / 1000 };
    constexpr int useconds{ (total_ms - (seconds * 1000)) * 1000 };
    struct timeval tv_out{};
    tv_out.tv_sec = seconds;
    tv_out.tv_usec = useconds;
    if (setsockopt(m_sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv_out, sizeof(tv_out)) == -1) {
        std::cerr << "Failed to set socket timeout\n";
        exit(EXIT_FAILURE);
    }

    const struct PingPacket packet{ build_icmp_packet() };
    const auto start_time{ std::chrono::steady_clock::now() };

    this->send(&packet, sizeof(packet));
    ++m_sequence_num;
    
    while (std::chrono::steady_clock::now() < deadline)
    {
        auto data_received{ this->receive(icmp_response_size) };
        auto end_time{ std::chrono::steady_clock::now() };
        auto duration{ std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(end_time - start_time) };

        if (data_received.size() == icmp_response_size) {
            struct PingPacket result{};
            std::memcpy(&result, &m_receive_buffer[IP_HEADER_SIZE], sizeof(struct PingPacket));

            if (check_reply_id(packet, result, getpid())) {
                std::cout << std::format("received reply from {}: time {:.2f}ms\n", address, duration.count());
                return;
            }
            std::cout << std::format("received unrelated message, containing {} bytes with response id {}\n", data_received.size(), result.header.un.echo.id);
        }
        std::cout << std::format("received unrelated message, containing {} bytes\n", data_received.size());
        
    }

    std::cout << std::format("ping to address {} timed out, failed to receive response after {}\n", address, timeout);
    
}

ICMPSocket::~ICMPSocket()
{
    ::close(m_sockfd);
    LOG_INFO("Closed socket!");
}
