/*
 * VUT FIT (2025/2026)
 * Author: Petr Hron (xhronpe00)
 * File: main.cc
 * Desc: Main entrypoint for program
*/

#include <iostream>
#include <cstdlib>
#include <cstring>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h> 
#include <sys/socket.h>
#include <unistd.h>

typedef unsigned char byte;

int main()
{
    std::cout << "hello, world\n";

    return EXIT_SUCCESS;
}
