/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.hpp
 * Desc: Hostname to IP resolver
*/

#pragma once

class icmp_socket
{
public:
    explicit icmp_socket(ResolvedHostname resolved_hostname);
    void ping(std::string_view address);
    ~icmp_socket();

private:
    std::vector<std::byte> m_receive_buffer;
    const struct ResolvedHostname m_rhostname;
    int m_sockfd;
};
