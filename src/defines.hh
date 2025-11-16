/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: defines.hh
 * Desc: Important definitions
*/

#ifndef DEFINES_H_
#define DEFINES_H_

#include <cstdint>
#include <netinet/ip_icmp.h>
#include <netinet/icmp6.h>

constexpr std::uintmax_t MAX_FILE_SIZE{ 1ULL << 32 }; // 4 GiB

constexpr std::size_t PACKET_SIZE{ 1024 };
constexpr std::size_t ETHERNET_HEADER_SIZE{ 14 };

constexpr std::size_t IP_HEADER_SIZE{ 20 };
constexpr std::size_t ICMP_HEADER_SIZE{ sizeof(struct icmphdr) };
constexpr std::size_t ICMP_PAYLOAD_SIZE{ PACKET_SIZE - ETHERNET_HEADER_SIZE - IP_HEADER_SIZE - ICMP_HEADER_SIZE };
constexpr std::size_t ICMP_DATA_PAYLOAD{ ICMP_PAYLOAD_SIZE - 9 }; // 9B is the aux custom protocol data sent before the actual file data

constexpr std::size_t IP6_HEADER_SIZE{ 40 };
constexpr std::size_t ICMP6_HEADER_SIZE{ sizeof(struct icmp6_hdr) };
constexpr std::size_t ICMP6_PAYLOAD_SIZE{ PACKET_SIZE - ETHERNET_HEADER_SIZE - IP6_HEADER_SIZE - ICMP6_HEADER_SIZE };
constexpr std::size_t ICMP6_DATA_PAYLOAD{ ICMP6_PAYLOAD_SIZE - 9 };

#endif
