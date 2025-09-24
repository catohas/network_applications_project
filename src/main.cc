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
#include "icmp_socket.hpp"
#include "icmp_server.hpp"
#include "logger.hpp"

int main(const int argc, char **argv)
{
    if (geteuid() != 0) {
        std::cerr << "Warning: This program requires root privileges for raw socket operations.\n";
        exit(EXIT_FAILURE);
    }

    const struct ParsedArgs args{ parse_args(argc, argv) };

    if (args.should_show_help_message) {
        std::cout << R"(Spuštění aplikace:
secret -r -s <ip|hostname> [-l]
-r : specifikace souboru pro přenos, může být zadán i s cestou (např. secret -r ../test.file)
-s <ip|hostname> : ip adresa/hostname na kterou se má soubor zaslat
-l : pokud je program spuštěn s tímto parametrem, jedná se o server, který naslouchá příchozím ICMP zprávám a ukládá soubor do stejného adresáře, kde byl spuštěn.)" << '\n';
    }

    if (args.is_listening_server) {
        class ICMPServer server{};
        server.run();
    }

    if (args.hostname.empty()) {
        std::cout << "Please provide -s <hostname> flag\n";
        exit(EXIT_SUCCESS);
    }

    class ICMPSocket icmp_socket{ args.hostname };
    for (int i { 0 }; i < 5; ++i) {
        icmp_socket.ping(args.hostname);
    }
    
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
