/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: args.hpp
 * Desc: Argument parser header file
*/

#pragma once

#include <filesystem>

struct ParsedArgs
{
    std::filesystem::path filepath_to_send;
    std::string hostname;
    bool is_listening_server;
    bool should_show_help_message;
};

struct ParsedArgs parse_args(const int argc, char **argv);
