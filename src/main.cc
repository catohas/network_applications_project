/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: main.cc
 * Desc: Main entrypoint for program
*/

#include <iostream>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cerrno>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h> 
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>

//typedef unsigned char byte;

struct resolved_hostname
{
    std::string ipver;
    union {
        struct in_addr ipv4_address{};
        struct in6_addr ipv6_address;
        
    };
    std::string ipstr;
    std::string original_hostname;
};

struct resolved_hostname resolve_hostname(const std::string& hostname)
{
    int status;
    struct addrinfo hints{};
    struct addrinfo *servinfo{}, *p{};
    char ipstr[INET6_ADDRSTRLEN];

    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if ((status = getaddrinfo(hostname.c_str(), nullptr, &hints, &servinfo)) != 0) {
        std::cerr << "getaddrinfo error: " << gai_strerror(status) << '\n';
        exit(EXIT_FAILURE);
    }

    struct resolved_hostname result = { .ipver = "", .ipv4_address = 0, .ipstr = "", .original_hostname = hostname };

    for (p = servinfo; p != nullptr; p = p->ai_next) {

        if (p->ai_family == AF_INET) {
            // IPv4
            const struct sockaddr_in* ipv4 = reinterpret_cast<struct sockaddr_in*>(p->ai_addr);
            inet_ntop(p->ai_family, &ipv4->sin_addr, ipstr, sizeof(ipstr));
            result.ipver = "IPv4";
            result.ipv4_address = ipv4->sin_addr;
            result.ipstr = std::string(ipstr);
        }
        else {
            // IPv6
            const struct sockaddr_in6* ipv6 = reinterpret_cast<struct sockaddr_in6*>(p->ai_addr);
            inet_ntop(p->ai_family, &ipv6->sin6_addr, ipstr, sizeof(ipstr));
            result.ipver = "IPv6";
            result.ipv6_address = ipv6->sin6_addr;
            result.ipstr = std::string(ipstr);
        }
        
    }

    freeaddrinfo(servinfo);
    return result;
}

int main(int argc, char **argv)
{
    const struct resolved_hostname result{ resolve_hostname("www.google.cz") };
    
    // int result{ ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP) };

    return EXIT_SUCCESS;
}
