/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: args.hh
 * Desc: Argument parser header file
*/

#ifndef ARGS_H_
#define ARGS_H_

#include <filesystem>

struct ParsedArgs
{
	std::filesystem::path filepath_to_send;
	std::string hostname;
	std::uint32_t usec_timeout{ 3000 };
	bool is_listening_server;
	bool should_show_help_message;
};

struct ParsedArgs parse_args(const int argc, char **argv);
[[nodiscard]] std::uint32_t parse_uint32(const std::string &str);

#endif
