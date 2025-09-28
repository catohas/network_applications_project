/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.cc
 * Desc: ICMP wrapper around the socket API with useful utility methods
*/

#include <algorithm>
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <cstring>
#include <string_view>
#include <ranges>

#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/ip.h>

#include "logger.hpp"
#include "icmp_socket.hpp"

ICMPSocket::ICMPSocket(const std::string& hostname)
     : m_sockfd{ -1 },
       m_sequence_num{ 1 }
{
    this->resolve_hostname(hostname);

    if (m_sockaddr.ss_family == AF_INET) {
        LOG_INFO("Trying to create AF_INET socket");
        m_sockfd = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    }
    else if (m_sockaddr.ss_family == AF_INET6) {
        LOG_INFO("Trying to create AF_INET6 socket");
        m_sockfd = ::socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
    }
    else {
        std::cerr << "IP version not defined while creating ICMP socket\n";
        exit(EXIT_FAILURE);
    }

    if (m_sockfd == -1) {
        std::cerr << "Failed to create socket (raw socket requires root)\n";
        exit(EXIT_FAILURE);
    }

    LOG_INFO(simple_format("Created socket, sockfd: ", m_sockfd));
}

/*
 std::uint16_t icmp_checksum(const void *buf, size_t len) {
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
    return (std::uint16_t)~sum;
}
*/

/*[[nodiscard]] std::uint16_t ICMPSocket::calculate_v4_checksum(const struct PingPacket& packet)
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
}*/

[[nodiscard]] std::uint16_t ICMPSocket::calculate_v4_checksum(const PingPacket& packet)
{
    std::uint32_t sum{ 0 };

    // checksum over ICMP header
    const auto *hdr{ reinterpret_cast<const std::uint16_t*>(&packet.header) };
    std::size_t hdr_len{ sizeof(packet.header) };

    for (; hdr_len > 1; hdr_len -= 2) {
        sum += *hdr++;
    }
    if (hdr_len == 1) { // odd byte left
        sum += *reinterpret_cast<const std::uint8_t*>(hdr);
    }

    // checksum over payload
    const auto *data{ reinterpret_cast<const std::uint16_t*>(packet.payload.data()) };
    std::size_t data_len{ packet.payload.size() };

    for (; data_len > 1; data_len -= 2) {
        sum += *data++;
    }
    if (data_len == 1) {
        sum += *reinterpret_cast<const std::uint8_t*>(data);
    }

    // fold to 16 bits
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return static_cast<std::uint16_t>(~sum);
}

[[nodiscard]] struct PingPacket ICMPSocket::build_icmp_packet(const std::vector<std::byte>& data) const noexcept
{
    struct PingPacket icmp_packet{};
    icmp_packet.header.type = ICMP_ECHO;
    icmp_packet.header.un.echo.id = static_cast<std::uint16_t>(getpid());
    icmp_packet.header.un.echo.sequence = htons(m_sequence_num);
    std::ranges::copy(data.begin(), data.end(), std::back_inserter(icmp_packet.payload));
    icmp_packet.header.checksum = ICMPSocket::calculate_v4_checksum(icmp_packet);
    return icmp_packet;
}

void dump_to_file(const std::string& filename, const void *data, const std::size_t size) {
    std::ofstream file(filename, std::ios::out | std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + filename);
    }

    file.write(static_cast<const char*>(data), static_cast<long>(size));
    if (!file) {
        throw std::runtime_error("Failed to write data to file");
    }
    
}

void ICMPSocket::send(const void *data, const std::size_t size) const
{
    const ssize_t result{ ::sendto(m_sockfd, data, size, 0, reinterpret_cast<const sockaddr*>(&m_sockaddr), sizeof(m_sockaddr)) };
    if (result == -1) {
        perror("::sendto() failed");
        throw std::runtime_error(simple_format("failed to send packet to address: ", m_readable_hostname));
    }
    else {
        LOG_INFO(simple_format("Sent ", result, " bytes to ", m_readable_hostname));
        //dump_to_file("sent_data.bin", data, size);
        //LOG_INFO(std::format("dumped {} bytes to file {}", size, "sent_data.bin"));
    }
}

void ICMPSocket::receive(const std::size_t bytes)
{
    m_receive_buffer.resize(bytes);
    const ssize_t bytes_received{ ::recvfrom(m_sockfd, m_receive_buffer.data(), m_receive_buffer.size(), 0, nullptr, nullptr) };
    if (bytes_received <= 0) {
        std::cerr << "error: received 0 bytes\n";
        return;
    }
    //m_receive_buffer.resize(static_cast<std::size_t>(bytes_received));
}

/*[[nodiscard]] bool ICMPSocket::check_reply(
    const PingPacket& sent,
    const PingPacket& received,
    int expected_id,
    uint16_t expected_seq) noexcept
{
    if (received.header.type != ICMP_ECHOREPLY) {
        return false;
    }
    if (received.header.code != 0) {
        return false;
    }
    if (received.header.un.echo.id != expected_id) {
        return false;
    }
    if (ntohs(received.header.un.echo.sequence) != expected_seq) {
        return false;
    }
    if (std::memcmp(sent.payload.data(),
                    received.payload.data(),
                    icmp_payload_size) != 0)
    {
        return false;
    }
    return true;
}*/

[[nodiscard]] bool ICMPSocket::check_reply(const PingPacket& sent, const PingPacket& received)
{
    if (received.header.type != ICMP_ECHOREPLY) {
        LOG_WARN(simple_format("received.header.type != ICMP_ECHOREPLY"));
        LOG_DEBUG(simple_format("received.header.type == ", received.header.type));
        return false;
    }
    if (received.header.code != 0) {
        LOG_WARN("received.header.code != 0)");
        return false;
    }
    if (received.header.un.echo.id != sent.header.un.echo.id) {
        LOG_WARN(simple_format("received.header.un.echo.id != sent.header.un.echo.id (", received.header.un.echo.id, " != ", sent.header.un.echo.id, ")"));
        return false;
    }
    if (sent.payload.size() != received.payload.size()) {
        LOG_WARN("sent.payload.size() != received.payload.size()");
        return false;
    }
    if (sent.payload != received.payload) {
        LOG_WARN("sent.payload != received.payload)");
        return false;
    }
    return true;
}

void ICMPSocket::ping(const std::vector<std::byte>& data)
{
    using namespace std::chrono_literals;
    constexpr std::chrono::milliseconds timeout{ 2500ms };
    const auto deadline{ std::chrono::steady_clock::now() + timeout };

    /*
    constexpr int ttl{ 64 };
    if (setsockopt(m_sockfd, SOL_IP, IP_TTL, &ttl, sizeof(ttl)) == -1) {
        std::cerr << "Failed to set socket TTL option\n";
        exit(EXIT_FAILURE);
    }
    */

    /*
    int val{ IP_PMTUDISC_DONT };
    if (setsockopt(m_sockfd, IPPROTO_IP, IP_MTU_DISCOVER, &val, sizeof(val)) == -1) {
        std::cerr << "Failed to set socket fragmentation option\n";
        exit(EXIT_FAILURE);
    }
    */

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

    const struct PingPacket sent_packet{ this->build_icmp_packet(data) };
    const auto start_time{ std::chrono::steady_clock::now() };

    // ICMP header + custom data payload, Ethernet and IP headers get filled automatically
    std::vector<std::byte> data_to_send(sizeof(struct icmphdr) + sent_packet.payload.size());
    std::memcpy(data_to_send.data(), &sent_packet.header, sizeof(struct icmphdr));
    std::memcpy(data_to_send.data() + sizeof(struct icmphdr), sent_packet.payload.data(), sent_packet.payload.size());
    this->send(data_to_send.data(), data_to_send.size());
    ++m_sequence_num;
    
    while (std::chrono::steady_clock::now() < deadline)
    {
        const std::size_t expected_bytes_to_receive{ IP_HEADER_SIZE + sizeof(struct icmphdr) + sent_packet.payload.size() };

        // We get back the IP header (20 bytes) + ICMP header (8 bytes) + rest of our payload
        this->receive(expected_bytes_to_receive);

        const auto end_time{ std::chrono::steady_clock::now() };
        const auto duration{ std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(end_time - start_time) };

        // this->receive resizes m_receive_buffer so this will always be true
        if (m_receive_buffer.size() == expected_bytes_to_receive) {

            //struct iphdr ip_header{};
            struct PingPacket received_packet{};

            const std::size_t payload_len{ expected_bytes_to_receive - IP_HEADER_SIZE - sizeof(struct icmphdr) };
            received_packet.payload.resize(payload_len);

            //std::memcpy(&ip_header, m_receive_buffer.data(), sizeof(struct iphdr));

            std::memcpy(&received_packet.header, &m_receive_buffer[IP_HEADER_SIZE], sizeof(struct icmphdr));
            std::memcpy(received_packet.payload.data(), &m_receive_buffer[IP_HEADER_SIZE + sizeof(struct icmphdr)], payload_len);

            /*std::uint16_t reply_id  = result.header.un.echo.id;
            std::uint16_t reply_seq = ntohs(result.header.un.echo.sequence);*/

            /*if (result.header.type == ICMP_ECHOREPLY &&
                result.header.code == 0 &&
                reply_id == getpid() &&
                reply_seq == m_sequence_num)
            {
                std::cout << "received reply from: " << address
                          << " time " << duration.count() << "ms\n";
                std::cout << "seq id of reply " << reply_seq << '\n';
                return;
            }
            else {
                continue;
            }*/

            if (ICMPSocket::check_reply(sent_packet, received_packet)) {
                //std::cout << "received_packet.header.un.frag.mtu: " << ntohs(received_packet.header.un.frag.mtu) << '\n';
                //std::cout << "received_packet.header.un.echo.id: " << ntohs(received_packet.header.un.echo.id) << '\n';
                std::cout << "received_packet.header.un.echo.sequence: " << ntohs(received_packet.header.un.echo.sequence) << '\n';

                //std::cout << "received reply from: " << address << " time " << duration.count() << "ms\n";
                std::cout << "received reply from: " << m_readable_hostname << " time " << duration.count() << "ms\n";

                //std::cout << "seq id of reply " << ntohs(result.header.un.echo.sequence) << '\n';
                return;
            }
            else {
                std::cout << "received unrelated message, containing " << m_receive_buffer.size() << " bytes with response id " << received_packet.header.un.echo.id << '\n';
                return;
            }
        }
    }

    //std::cout << "ping to address " << address << " timed out, failed to receive response after " << timeout.count() << "ms\n";
    std::cout << "ping to address " << m_readable_hostname << " timed out, failed to receive response after " << timeout.count() << "ms\n";
}

ICMPSocket::~ICMPSocket()
{
    ::close(m_sockfd);
    LOG_INFO("Closed socket!");
}
