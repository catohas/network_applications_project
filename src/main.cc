/*
 * VUT FIT (2025/2026) Winter semester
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
#include <thread>
#include <netinet/ip_icmp.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "args.hh"
#include "encryption.hh"
#include "icmp_client.hh"
#include "icmp_server.hh"
#include "file_loader.hh"
#include "icmp_ftp.hh"
#include "logger.hh"
#include "utils.hh"

void print_help()
{
	if (geteuid() != 0) {
		std::cout << "Program vyžaduje oprávnění administrátora.\n";
	}
	std::cout << R"(Spuštění aplikace:
secret -r <filepath> -s <ip|hostname> -t <timeout> [-l]
-r <filepath> : specifikace souboru pro přenos, může být zadán i relativní cestou (např. secret -r ../test.file)
-s <ip|hostname> : ip adresa/hostname na kterou se má soubor zaslat
-t <timeout> : časový interval (v mikrosekundách) mezi odesláním jednotlivých ICMP zpráv (default je 4000us)
-l : pokud je program spuštěn s tímto parametrem, tak se jedná se o server který naslouchá příchozím ICMP zprávám a ukládá soubor do stejného adresáře, kde byl program spuštěn.
     při použití tohoto parametru se nevyužívají parametry -r, -s a -t
-h : zobrazí tuto nápovědu)" << '\n';
}

int main(const int argc, char **argv)
{
	const struct ParsedArgs args{ parse_args(argc, argv) };

	if (args.should_show_help_message) {
		print_help();
		return EXIT_SUCCESS;
	}

	if (geteuid() != 0) {
		std::cerr << "Warning: This program requires root privileges for raw socket operations.\n";
		return EXIT_FAILURE;
	}

	if (args.is_listening_server) {
		class ICMPServer server{};
		server.run();
		return EXIT_SUCCESS;
	}

	if (args.hostname.empty()) {
		std::cout << "Please provide -s <hostname> flag\n";
		print_help();
		return EXIT_FAILURE;
	}

	if (args.filepath_to_send.empty()) {
		std::cout << "Please provide -r <file_path> flag\n";
		print_help();
		return EXIT_FAILURE;
	}

	class ICMPClient icmp_client{ args.hostname };
	class FileLoader file_loader{ args.filepath_to_send };

	const std::uintmax_t file_size{ file_loader.get_file_size() };
	if (file_size > MAX_FILE_SIZE) {
		std::cerr << "Max supported file size is 4GiB\n";
		return EXIT_FAILURE;
	}

	std::size_t icmp_data_payload_size{ 0 };
	const enum IPVersion version{ icmp_client.get_ip_version() };
	if (version == IPVersion::V4) {
		icmp_data_payload_size = ICMP_DATA_PAYLOAD;
	}
	else if (version == IPVersion::V6) {
		icmp_data_payload_size = ICMP6_DATA_PAYLOAD;
	}

	// ceil division, calculate number of chunks needed to fit entire file
	const std::uint32_t file_chunk_amount{ static_cast<std::uint32_t>((file_size + icmp_data_payload_size - 1) / icmp_data_payload_size) };
	LOG_INFO(simple_format("File data that will be sent per ICMP ping: ", icmp_data_payload_size));
	LOG_INFO(simple_format("Amount of chunks to send: ", file_chunk_amount));

	const std::uint16_t filename_length{ static_cast<std::uint16_t>(args.filepath_to_send.filename().string().length()) };

	const std::vector initial_message{
		ClientSide::build_init_message(
				file_chunk_amount,
				static_cast<std::uint32_t>(file_loader.get_file_size()),
				filename_length,
				args.filepath_to_send.filename()
				)
	};
	icmp_client.ping(initial_message);

	std::vector chunk{ file_loader.get_chunk(icmp_data_payload_size) };
	std::uint32_t packet_counter{ 1 };
	while (!chunk.empty()) {
		icmp_client.ping(ClientSide::build_data_message(packet_counter, chunk));
		chunk = file_loader.get_chunk(icmp_data_payload_size);
		packet_counter++;
		std::this_thread::sleep_for(std::chrono::microseconds(args.usec_timeout));
	}

	const std::vector final_message{
		ClientSide::build_final_message(sha256_bytes(file_loader.get_file_bytes()))
	};
	icmp_client.ping(final_message);

	return EXIT_SUCCESS;
}
