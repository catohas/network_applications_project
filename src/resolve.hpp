/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: resolve.hpp
 * Desc: Hostname resolver header
*/

#pragma once

#include "ipversion.hpp"

struct ResolvedHostname
{
    IPVersion ipver;
    union {
        struct in_addr ipv4_address{};
        struct in6_addr ipv6_address;
        
    };
    std::string ipstr;
    std::string original_hostname;
};
