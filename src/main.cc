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
#include "file_loader.hpp"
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
        const class ICMPServer server{};
        server.run();
    }

    if (args.hostname.empty()) {
        std::cout << "Please provide -s <hostname> flag\n";
        exit(EXIT_SUCCESS);
    }

    class ICMPSocket icmp_socket{ args.hostname };
    class FileLoader file_loader{ "text.txt" };
    std::vector<std::byte> chunk{};
    while ((chunk = file_loader.get_chunk(18)).size()) {
        icmp_socket.ping(args.hostname, chunk);
    }

    /*
    class ICMPSocket icmp_socket{ args.hostname };
    for (int i { 0 }; i < 1; ++i) {
        std::vector<std::byte> data{};
        for (std::size_t j{ 0 }; j < 26; ++j) {
            data.emplace_back(std::byte(j + 65));
        }
        icmp_socket.ping(args.hostname, data);
    }
    */

    return EXIT_SUCCESS;
}
