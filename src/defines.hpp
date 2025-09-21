/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: defines.hpp
 * Desc: Important definitions
*/

#pragma once

#include <netinet/ip_icmp.h>

// Classic MTU is 1500, however not even 1300 was working so 1200 it is
constexpr std::size_t MAX_PACKET_SIZE{ 1200 };
constexpr std::size_t IP_HEADER_SIZE{ 20 };
constexpr std::size_t ICMP_HEADER_SIZE{ sizeof(struct icmphdr) };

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
