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
#include <cmath>

#include <arpa/inet.h>
#include <netdb.h>
#include <span>
#include <netinet/ip_icmp.h> 
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <openssl/sha.h>

#include "args.hpp"
#include "icmp_socket.hpp"
#include "icmp_server.hpp"
#include "file_loader.hpp"
#include "network_protocol.hpp"
#include "logger.hpp"

std::vector<std::byte> sha256_bytes(const std::vector<std::byte>& data)
{
    std::vector<std::byte> hash(SHA256_DIGEST_LENGTH);
    SHA256(reinterpret_cast<const unsigned char *>(data.data()), data.size(), reinterpret_cast<unsigned char *>(hash.data()));
    return hash;
}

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
        exit(EXIT_SUCCESS);
    }

    if (args.is_listening_server) {
        const class ICMPServer server{};
        server.run(); // [[noreturn]]
    }

    if (args.hostname.empty()) {
        std::cout << "Please provide -s <hostname> flag\n";
        exit(EXIT_FAILURE);
    }

    if (args.filepath_to_send.empty()) {
        std::cout << "Please provide -r <file_path> flag\n";
        exit(EXIT_FAILURE);
    }

    class ICMPSocket icmp_socket{ args.hostname };
    class FileLoader file_loader{args.filepath_to_send };

    const std::uintmax_t file_size{ file_loader.get_file_size() };
    if (file_size > MAX_FILE_SIZE) {
        std::cerr << "Max supported file size is 4GiB\n";
        exit(EXIT_FAILURE);
    }

    const std::uint32_t file_chunk_amount{ static_cast<std::uint32_t>((file_size + ICMP_DATA_PAYLOAD - 1) / ICMP_DATA_PAYLOAD) };
    LOG_INFO(simple_format("file data that will be sent per ICMP ping: ", ICMP_DATA_PAYLOAD));
    LOG_INFO(simple_format("amount of chunks to send: ", file_chunk_amount));

    const std::uint16_t filename_length{ static_cast<std::uint16_t>(args.filepath_to_send.filename().string().length()) };

    const std::vector<std::byte> initial_message{
        ClientSide::build_init_message(
            file_chunk_amount,
            static_cast<std::uint32_t>(file_loader.get_file_size()),
            filename_length,
            args.filepath_to_send.filename()
        )
    };

    icmp_socket.ping(initial_message);

    std::size_t icmp_data_payload_size{ 0 };
    const enum IPVersion version{ icmp_socket.get_ip_version() };
    if (version == IPVersion::V4) {
        icmp_data_payload_size = ICMP_DATA_PAYLOAD;
    }
    else if (version == IPVersion::V6) {
        icmp_data_payload_size = ICMP6_DATA_PAYLOAD;
    }

    std::vector<std::byte> chunk{ file_loader.get_chunk(icmp_data_payload_size) };
    std::uint32_t packet_counter{ 1 };
    while (!chunk.empty()) {
        icmp_socket.ping(ClientSide::build_data_message(packet_counter, chunk));
        chunk = file_loader.get_chunk(icmp_data_payload_size);
        packet_counter++;
    }

    const std::vector<std::byte> final_message{ ClientSide::build_final_message(sha256_bytes(file_loader.get_file_bytes())) };
    icmp_socket.ping(final_message);

    return EXIT_SUCCESS;
}
