/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_server.hpp
 * Desc: ICMP response server header
*/

#pragma once

class ICMPServer {
public:
    explicit ICMPServer();
    [[noreturn]] void run() const;
    ~ICMPServer();

private:
    int m_sockfd;
};
