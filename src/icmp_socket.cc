/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.cc
 * Desc: ICMP wrapper around the socket API with useful utility methods
*/

#include <iostream>
#include <vector>

#include <unistd.h>
#include <arpa/inet.h>

#include "resolve.hpp"
#include "icmp_socket.hpp"

icmp_socket::icmp_socket(ResolvedHostname resolved_hostname) : m_rhostname{ std::move(resolved_hostname) }, m_sockfd{ -1 }
{
    if (m_rhostname.ipver == IPVersion::V4) {
        m_sockfd = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    }
    else if (m_rhostname.ipver == IPVersion::V6) {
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

    std::cout << "Created socket, sockfd: " << m_sockfd << "\n";
    
}

void icmp_socket::ping(std::string_view address) {
    return; 
}

/*
void send(const void *data, std::size_t size) const
{
    ssize_t result = ::sendto(m_sockfd, data, size, 0, (sockaddr *)&m_sockaddr_in, sizeof(m_sockaddr_in));
    if (result <= 0)
    {
        throw std::runtime_error(fmt::format("could not send packet to '{}'", m_address));
    }
}
*/
    
icmp_socket::~icmp_socket()
{
    ::close(m_sockfd);
    std::cout << "Closed socket!\n";
}
