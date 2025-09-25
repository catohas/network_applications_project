/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.hpp
 * Desc: Hostname to IP resolver
*/

#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <netinet/ip_icmp.h>
#include <cstdint>

#include "defines.hpp"

constexpr std::size_t icmp_payload_size{ PACKET_SIZE - ETHERNET_HEADER_SIZE - IP_HEADER_SIZE - ICMP_HEADER_SIZE };

struct PingPacket
{
    //explicit PingPacket(const std::size_t packet_payload_size) : payload(packet_payload_size)  { }
    struct icmphdr header{};
    std::vector<std::byte> payload{};
};

//constexpr std::size_t icmp_response_size{ IP_HEADER_SIZE + sizeof(struct PingPacket) };

class ICMPSocket
{
public:
    explicit ICMPSocket(const std::string& hostname);
    void ping(const std::string_view address, const std::vector<std::byte>& data);
    ~ICMPSocket();

private:
    void resolve_hostname(const std::string& hostname);
    void send(const void *data, const std::size_t size) const;
    void receive(const std::size_t bytes);
    [[nodiscard]] static bool check_reply_id(const PingPacket& sent, const PingPacket& received, const int expected_id);
    [[nodiscard]] static std::uint16_t calculate_v4_checksum(const struct PingPacket& packet);
    [[nodiscard]] struct PingPacket build_icmp_packet(const std::vector<std::byte>& data) const noexcept;

    int m_sockfd;
    std::string m_readable_hostname;
    std::uint16_t m_sequence_num;
    struct sockaddr_storage m_sockaddr{};
    std::vector<std::byte> m_receive_buffer{};
};
