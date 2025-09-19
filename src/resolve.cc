/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: resolve.cc
 * Desc: Hostname to IP resolver
*/

#include <string>
#include <cstdlib>
#include <cstring>

#include <arpa/inet.h>
#include <netdb.h>

#include "resolve.hpp"

[[nodiscard]] struct ResolvedHostname resolve_hostname(const std::string& hostname)
{
    int status;
    struct addrinfo hints{};
    struct addrinfo *servinfo{};
    const struct addrinfo *p{};
    char ipstr[INET6_ADDRSTRLEN];

    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if ((status = getaddrinfo(hostname.c_str(), nullptr, &hints, &servinfo)) != 0) {
        std::cerr << "getaddrinfo error: " << gai_strerror(status) << '\n';
        exit(EXIT_FAILURE);
    }

    struct ResolvedHostname result = {
        .ipver = IPVersion::Unknown,
        .ipv4_address = 0,
        .ipstr = "",
        .original_hostname = hostname
    };

    for (p = servinfo; p != nullptr; p = p->ai_next) {

        if (p->ai_family == AF_INET) {
            // IPv4
            const struct sockaddr_in* ipv4 = reinterpret_cast<struct sockaddr_in*>(p->ai_addr);
            inet_ntop(p->ai_family, &ipv4->sin_addr, ipstr, sizeof(ipstr));
            result.ipver = IPVersion::V4;
            result.ipv4_address = ipv4->sin_addr;
            result.ipstr = std::string(ipstr);
        }
        else {
            // IPv6
            const struct sockaddr_in6* ipv6 = reinterpret_cast<struct sockaddr_in6*>(p->ai_addr);
            inet_ntop(p->ai_family, &ipv6->sin6_addr, ipstr, sizeof(ipstr));
            result.ipver = IPVersion::V6;
            result.ipv6_address = ipv6->sin6_addr;
            result.ipstr = std::string(ipstr);
        }
        
    }

    freeaddrinfo(servinfo);
    return result;
}
