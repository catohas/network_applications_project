/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: args.cc
 * Desc: Argument parser
*/

#include <iostream>
#include <filesystem>

#include "args.hpp"

/*
 * ./secret -r <file> -s <ip|hostname> [-l]
 * -r <file> : specifikace souboru pro přenos, může být zadán i s cestou (např. secret -r ../test.file)
 * -s <ip|hostname> : ip adresa/hostname na kterou se má soubor zaslat
 * -l : pokud je program spuštěn s tímto parametrem, jedná se o server, který naslouchá příchozím ICMP zprávám a ukládá soubor do stejného adresáře, kde byl spuštěn.
 t -h : dodatečné přidáno, zobrazí help zprávu uživateli
*/
struct ParsedArgs parse_args(int argc, char **argv)
{
    struct ParsedArgs args{};
    
    for (int i{ 1 }; i < argc; ++i) {
        
        if (std::string_view(argv[i]) == "-r") {
           ++i;
            if (i >= argc) {
                std::cout << "-r flag expects argument of 'filepath'";
                exit(EXIT_SUCCESS);
            }
            else {
                std::filesystem::path file_to_send{ std::string(argv[i]) };
                if (!std::filesystem::exists(file_to_send)) {
                    std::cerr << "Please provide a path to an existing file\n";
                    exit(EXIT_FAILURE);
                }
                else if (!std::filesystem::is_regular_file(file_to_send)) {
                    std::cerr << "Please provide a normal file\n";
                    exit(EXIT_FAILURE);
                }
                args.filepath_to_send = std::filesystem::path(std::string(argv[i]));
            }
        }

        else if (std::string_view(argv[i]) == "-s") {
            ++i;
            if (i >= argc) {
                std::cout << "-s flag expects argument of 'ip_address' or 'hostname'\n" ;
                exit(EXIT_SUCCESS);
            }
            else {
                args.hostname = std::string(argv[i]);
            }
        }
        
        else if (std::string_view(argv[i]) == "-l") {
            args.is_listening_server = true;
        }
        
        else if (std::string_view(argv[i]) == "-h") {
            args.should_show_help_message = true;
        }
    }
    
    return args;
}
