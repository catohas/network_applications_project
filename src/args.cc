/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: args.cc
 * Desc: Argument parser
*/

#include <iostream>
#include <filesystem>

#include "args.hh"

[[nodiscard]] std::uint32_t parse_uint32(const std::string &str)
{
	// reject negative numbers
	if (!str.empty() && str[0] == '-') {
		throw std::invalid_argument("Negative numbers are not allowed for uint32_t");
	}

	std::size_t pos = 0;
	const unsigned long value{ std::stoul(str, &pos, 10) };

	// check for leftover characters
	if (pos != str.size()) {
		throw std::invalid_argument("Invalid characters in input");
	}

	// range check
	if (value > std::numeric_limits<std::uint32_t>::max()) {
		throw std::out_of_range("Value exceeds uint32_t range");
	}

	return static_cast<std::uint32_t>(value);
}

/*
 * ./secret -r <file> -s <ip|hostname> [-l]
 * -r <file> : specifikace souboru pro přenos, může být zadán i s cestou (např. secret -r ../test.file)
 * -s <ip|hostname> : ip adresa/hostname na kterou se má soubor zaslat
 * -l : pokud je program spuštěn s tímto parametrem, jedná se o server, který naslouchá příchozím ICMP zprávám a ukládá soubor do stejného adresáře, kde byl spuštěn.
 t -h : dodatečné přidáno, zobrazí help zprávu uživateli
*/
[[nodiscard]] struct ParsedArgs parse_args(const int argc, char **argv)
{
	struct ParsedArgs args{};

	for (int i{ 1 }; i < argc; ++i) {

		if (std::string_view(argv[i]) == "-r") {
			++i;
			if (i >= argc) {
				std::cerr << "-r flag expects argument of 'filepath'\n";
				exit(EXIT_FAILURE);
			}
			std::filesystem::path file_to_send{ std::string(argv[i]) };
			if (!std::filesystem::exists(file_to_send)) {
				std::cerr << "Please provide a path to an existing file\n";
				exit(EXIT_FAILURE);
			}
			if (!std::filesystem::is_regular_file(file_to_send)) {
				std::cerr << "Please provide a normal file\n";
				exit(EXIT_FAILURE);
			}
			args.filepath_to_send = std::filesystem::path(std::string(argv[i]));
		}

		else if (std::string_view(argv[i]) == "-s") {
			++i;
			if (i >= argc) {
				std::cerr << "-s flag expects argument of 'ip_address' or 'hostname'\n";
				exit(EXIT_FAILURE);
			}
			args.hostname = std::string(argv[i]);
		}

		else if (std::string_view(argv[i]) == "-t") {
			++i;
			if (i >= argc) {
				std::cerr << "-t flag expects argument of 'timeout'\n";
				exit(EXIT_FAILURE);
			}

			if (argv[i][0] == '-') {
				std::cerr << "Negative numbers not allowed as 'timeout'\n";
				exit(EXIT_FAILURE);
			}

			try {
				args.usec_timeout = static_cast<std::uint32_t>(std::stoul(argv[i]));
			}
			catch (const std::invalid_argument &) {
				std::cerr << "Invalid input, timeout not a number\n";
				exit(EXIT_FAILURE);
			}
			catch (const std::out_of_range &) {
				std::cerr << "Number out of range for uint32\n";
				exit(EXIT_FAILURE);
			}

		}

		else if (std::string_view(argv[i]) == "-l") {
			args.is_listening_server = true;
		}

		else if (std::string_view(argv[i]) == "-h") {
			args.should_show_help_message = true;
		}
	}

	// user ran program without args or only with help arg
	if (!args.is_listening_server && args.filepath_to_send.empty() && args.hostname.empty()) {
		args.should_show_help_message = true;
	}

	return args;
}
