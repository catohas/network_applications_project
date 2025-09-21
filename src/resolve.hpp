/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: resolve.hpp
 * Desc: Hostname resolver header
*/

#pragma once

#include "ipversion.hpp"
// #include "icmp_socket.hpp"

/*
struct ResolvedHostname
{
    IPVersion ipver;
    union {
        struct in_addr ipv4_address{};
        struct in6_addr ipv6_address;
    };
    union {
        struct sockaddr_in ipv4_sockaddr;
        struct sockaddr_in6 ipv6_sockaddr;
    };
    std::string ipstr;
    std::string original_hostname;
};
*/

// void ICMPSocket::resolve_hostname(const std::string& hostname);
