/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.hpp
 * Desc: Hostname to IP resolver
*/

#pragma once

#include <string>
#include <vector>
#include <netinet/ip_icmp.h>

#include "defines.hpp"
#include "resolve.hpp"

constexpr std::size_t icmp_payload_size{ MAX_PACKET_SIZE - IP_HEADER_SIZE - sizeof(struct icmphdr) };

struct PingPacket
{
    struct icmphdr header;
    std::byte payload[icmp_payload_size];
};

constexpr std::size_t icmp_response_size{ IP_HEADER_SIZE + sizeof(struct PingPacket) };

class ICMPSocket
{
public:
    explicit ICMPSocket(const std::string& hostname);
    void resolve_hostname(const std::string& hostname);
    [[nodiscard]] static uint16_t calculate_v4_checksum(const struct PingPacket& packet);
    void send(const void *data, const std::size_t size) const;
    [[nodiscard]] std::vector<std::byte> receive(const std::size_t bytes);
    [[nodiscard]] static bool check_reply_id(const PingPacket& sent, const PingPacket& received, const int expected_id);
    void ping(const std::string_view address);
    ~ICMPSocket();

private:
    [[nodiscard]] struct PingPacket build_icmp_packet() noexcept;
    //const struct ResolvedHostname m_rhostname;
    std::vector<std::byte> m_receive_buffer;
    int m_sockfd;
    struct sockaddr_storage m_sockaddr;
    std::string m_name;
    uint16_t m_sequence_num;
    //std::string m_address;
};
