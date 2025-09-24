/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: resolve.cc
 * Desc: Hostname to IP resolver
*/

#include <iostream>
#include <string>
#include <memory>
#include <cstdlib>
#include <cstring>

#include <arpa/inet.h>
#include <netdb.h>

#include "resolve.hpp"
#include "logger.hpp"
#include "icmp_socket.hpp"

//[[nodiscard]] struct ResolvedHostname ICMPSocket::resolve_hostname(const std::string& hostname)
void ICMPSocket::resolve_hostname(const std::string& hostname)
{
    int status;
    struct addrinfo hints{};
    struct addrinfo *servinfo{};
    const struct addrinfo *p{};

    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if ((status = getaddrinfo(hostname.c_str(), nullptr, &hints, &servinfo)) != 0) {
        std::cerr << "getaddrinfo error: " << gai_strerror(status) << '\n';
        exit(EXIT_FAILURE);
    }

    char ipstr[INET6_ADDRSTRLEN];
    
    /*
    struct ResolvedHostname result = {
        .ipver = IPVersion::Unresolved,
        .ipv4_address = {},
        .ipv4_sockaddr = {},
        .ipstr = "",
        .original_hostname = hostname
    };
    */

    bool resolved{ false };

    for (p = servinfo; p != nullptr; p = p->ai_next) {
        
        const void *addr{ nullptr };

        if (p->ai_family == AF_INET) {
            
            // IPv4
            auto *ipv4_sockaddr = reinterpret_cast<struct sockaddr_in*>(p->ai_addr);
            addr = reinterpret_cast<void*>(&ipv4_sockaddr->sin_addr);
                
            //inet_ntop(p->ai_family, &ipv4_sockaddr->sin_addr, ipstr, sizeof(ipstr));

            /*
            result.ipver = IPVersion::V4;
            result.ipv4_address = ipv4_sockaddr->sin_addr;
            result.ipv4_sockaddr = *ipv4_sockaddr;
            result.ipstr = std::string(ipstr);
            */
            
            m_sockaddr.ss_family = AF_INET;
            std::memcpy(&m_sockaddr, ipv4_sockaddr, sizeof(struct sockaddr_in));
            resolved = true;
            LOG_INFO("Resolved to IPv4");
        }
        else if (p->ai_family == AF_INET6) {
            
            // IPv6
            auto *ipv6_sockaddr = reinterpret_cast<struct sockaddr_in6*>(p->ai_addr);
            addr = reinterpret_cast<void*>(&ipv6_sockaddr->sin6_addr);
            
            //inet_ntop(p->ai_family, &ipv6_sockaddr->sin6_addr, ipstr, sizeof(ipstr));
            
            /*
            result.ipver = IPVersion::V6;
            result.ipv6_address = ipv6_sockaddr->sin6_addr;
            result.ipv6_sockaddr = *ipv6_sockaddr;
            result.ipstr = std::string(ipstr);
            */
            m_sockaddr.ss_family = AF_INET6;
            std::memcpy(&m_sockaddr, ipv6_sockaddr, sizeof(struct sockaddr_in6));
            resolved = true;
            LOG_INFO("Resolved to IPv6");
        }

        if (addr) {
            inet_ntop(p->ai_family, addr, ipstr, sizeof(ipstr));
            m_readable_hostname = std::string(ipstr);
            LOG_INFO(simple_format("Set m_readable_hostname to ", m_readable_hostname));
            break;
        }
        
    }

    freeaddrinfo(servinfo);

    if (!resolved) {
        throw std::runtime_error(simple_format("Failed to resolve: ", hostname));
    }
    
    //return result;
}
