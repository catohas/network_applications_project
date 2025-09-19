/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: main.cc
 * Desc: Main entrypoint for program
*/

#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstring>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/ip_icmp.h> 
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "args.hpp"
#include "defines.hpp"
#include "icmp_socket.hpp"

namespace {
    constexpr std::size_t icmp_payload_size{ MAX_PACKET_SIZE - IP_HEADER_SIZE - sizeof(struct icmphdr) };
}

struct PingPacket
{
    struct icmphdr header;
    std::byte payload[icmp_payload_size];
};

namespace {
    constexpr std::size_t icmp_response_size{ IP_HEADER_SIZE + sizeof(struct PingPacket) };
}

int main(const int argc, char **argv)
{
    if (geteuid() != 0) {
        std::cerr << "Warning: This program requires root privileges for raw socket operations.\n";
        exit(EXIT_FAILURE);
    }

    struct ParsedArgs args{ parse_args(argc, argv) };

    /*
    std::cout << args.filepath_to_send << '\n';
    std::cout << args.hostname << '\n';
    std::cout << args.is_listening_server << '\n';
    std::cout << args.should_show_help_message << '\n';
    exit(EXIT_SUCCESS);
    */
    
    // next up try to send ping
    // parse file
    // split up into multiple pings to fit into 1500B

    /*
    const struct ResolvedHostname result{ resolve_hostname("www.fit.vut.cz") };

    std::cout << result.original_hostname << std::endl;
    std::cout << result.ipstr << std::endl;
    if (result.ipver == IPVersion::V4) {
        std::cout << "IPv4\n";
    }
    else if (result.ipver == IPVersion::V6) {
        std::cout << "IPv6\n";
    }
    else {
        std::cerr << "Invalid IP version\n";
    }

    icmp_socket icmp_socket{result };
    */

    return EXIT_SUCCESS;
}
