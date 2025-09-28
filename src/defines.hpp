/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: defines.hpp
 * Desc: Important definitions
*/

#pragma once

#include <netinet/ip_icmp.h>

// MTU is 1500B, however not even a 1300B ICMP packet was working so 1024B it is
constexpr std::size_t PACKET_SIZE{ 1024 };
constexpr std::size_t ETHERNET_HEADER_SIZE{ 14 };
constexpr std::size_t IP_HEADER_SIZE{ 20 };
constexpr std::size_t ICMP_HEADER_SIZE{ sizeof(struct icmphdr) };

constexpr std::size_t ICMP_PAYLOAD_SIZE{ PACKET_SIZE - ETHERNET_HEADER_SIZE - IP_HEADER_SIZE - ICMP_HEADER_SIZE };
constexpr std::size_t ICMP_DATA_PAYLOAD{ ICMP_PAYLOAD_SIZE - 7 }; // 7B is the aux data sent before the file data

/*
constexpr std::size_t DEFAULT_MTU = 1500;
constexpr std::size_t IPV4_HDR_LEN = 20;
constexpr std::size_t IPV6_HDR_LEN = 40;
constexpr std::size_t ICMP_HDR_LEN  = 8;

std::size_t compute_max_icmp_payload(std::size_t mtu = DEFAULT_MTU,
                                     bool ipv6 = false,
                                     std::size_t reserve = 0) noexcept
{
    std::size_t ip_hdr = ipv6 ? IPV6_HDR_LEN : IPV4_HDR_LEN;
    if (mtu <= ip_hdr + ICMP_HDR_LEN + reserve) return 0;
    return mtu - ip_hdr - ICMP_HDR_LEN - reserve;
}
*/
