/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_server.cc
 * Desc: ICMP response server
*/

#include <arpa/inet.h>
#include <netinet/ip_icmp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <csignal>
#include <fstream>

#include "icmp_server.hpp"
#include "icmp_socket.hpp"
#include "file_rebuilder.hpp"
#include "defines.hpp"
#include "logger.hpp"
#include "network_protocol.hpp"

/*
static std::uint16_t calculate_v4_checksum(const void *data, std::size_t len)
{
    uint32_t sum{ 0 };
    const auto *buf{ static_cast<const std::uint16_t*>(data) };
    while (len > 1) {
        sum += *buf++;
        len -= 2;
    }
    if (len == 1) {
        sum += *reinterpret_cast<const std::uint8_t*>(buf);
    }
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    return static_cast<std::uint16_t>(~sum);
}
*/

ICMPServer::ICMPServer() : m_sockfd{ -1 }
{
    m_sockfd = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (m_sockfd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    std::cout << "ICMP socket opened. Listening for echo requests...\n";
}

[[noreturn]] void ICMPServer::run() const
{
    struct sockaddr_in sender_addr{};
    socklen_t addr_len{ sizeof(sender_addr) };

    class ServerSide::Receiver receiver{};

    while (true) {
        std::vector<std::byte> buffer(PACKET_SIZE);

        const ssize_t bytes_received{ ::recvfrom(
            m_sockfd,
            buffer.data(),
            buffer.size(),
            0,
            reinterpret_cast<struct sockaddr*>(&sender_addr),
            &addr_len
        ) };

        if (bytes_received <= 0) {
            continue;
        }

        if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr)) {
            std::cerr << "Received less than IP + ICMP header, ignoring...\n";
            continue;
        }

        const auto *icmp_req{ reinterpret_cast<struct icmphdr*>(buffer.data() + IP_HEADER_SIZE) };

        if (icmp_req->type == ICMP_ECHO) {
            const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - IP_HEADER_SIZE - sizeof(struct icmphdr) };

            // Extract ICMP payload into its own vector
            std::vector<std::byte> payload(
                buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr),
                buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr) + payload_len
            );

            LOG_DEBUG(simple_format("Received ICMP echo with payload_len=", payload_len));

            // Let the receiver handle it
            receiver.process_packet(payload);

            if (receiver.is_complete()) {
                receiver.save_file();
                std::cout << "File received and saved. Exiting...\n";
                exit(EXIT_SUCCESS);
            }
        }
    }
}

/*
[[noreturn]] void ICMPServer::run() const
{
    struct sockaddr_in sender_addr{};
    socklen_t addr_len{ sizeof(sender_addr) };

    // filename should also be transported
    class FileRebuilder file_rebuilder{ "received.txt" };

    // and file size also, hardcoded for testing
    std::size_t expected_pings_to_receive{ 11 };

    while (expected_pings_to_receive > 0) {

        std::vector<std::byte> buffer(PACKET_SIZE);

        const ssize_t bytes_received{ ::recvfrom(m_sockfd, buffer.data(), buffer.size(), 0, reinterpret_cast<struct sockaddr*>(&sender_addr), &addr_len) };

        if (bytes_received <= 0) continue;

        if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr)) {
            std::cerr << "received less bytes than ip header and icmp header combined, ignoring...\n";
            continue;
        }

        const auto *icmp_req{ reinterpret_cast<struct icmphdr*>(buffer.data() + IP_HEADER_SIZE) };

        if (icmp_req->type == ICMP_ECHO) {
            std::cout << "Received ICMP echo request from " << inet_ntoa(sender_addr.sin_addr) << '\n';

            const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - IP_HEADER_SIZE - sizeof(struct icmphdr) };
            //std::vector<std::byte> icmp_payload_data(payload_len);
            // std::memcpy(icmp_payload_data.data(), buffer.data() + IP_HEADER_SIZE + sizeof(struct icmphdr), payload_len);

            LOG_DEBUG(simple_format("payload_len is: ", payload_len));
            LOG_DEBUG("first bytes of received payload: ");
            for (std::size_t i{ 0 }; i < 5; ++i) {
                std::cout << static_cast<const char>(*(buffer.data() + IP_HEADER_SIZE + sizeof(struct icmphdr) + i)) << ' ';
            }
            std::cout << " ...\n";

            // wonky way of removing ip and icmp headers
            for (std::size_t i{ 0 }; i < IP_HEADER_SIZE+sizeof(struct icmphdr); ++i) {
                buffer.erase(buffer.begin());
            }

            // get rid of zero bytes preallocated by the way buffer is initialized
            while (!buffer.empty() && buffer[buffer.size()-1] == static_cast<std::byte>(0)) {
                buffer.pop_back();
            }

            file_rebuilder.add_bytes(buffer);
            --expected_pings_to_receive;

            //file_rebuilder.save_file();
            //exit(EXIT_SUCCESS);

            // here was a comment
            // here was a comment
            // here was a comment

            const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - IP_HEADER_SIZE - sizeof(struct icmphdr) };
            struct PingPacket reply{ payload_len };

            reply.header.type = ICMP_ECHOREPLY;
            reply.header.code = 0;
            reply.header.un.echo.id = icmp_req->un.echo.id;
            reply.header.un.echo.sequence = icmp_req->un.echo.sequence;
            //reply.header.un.echo.sequence = htons(ntohs(icmp_req->un.echo.sequence)+10);
            //reply.header.un.echo.sequence = htons(999);

            std::memcpy(reply.payload.data(), buffer.data() + IP_HEADER_SIZE + sizeof(struct icmphdr), payload_len);

            const std::size_t reply_size{ sizeof(struct icmphdr) + payload_len };

            std::vector<std::byte> out_buffer(reply_size);
            std::memcpy(out_buffer.data(), &reply.header, sizeof(struct icmphdr));
            std::memcpy(out_buffer.data() + sizeof(struct icmphdr), reply.payload.data(), payload_len);

            auto *icmp_hdr { reinterpret_cast<struct icmphdr*>(out_buffer.data()) };
            icmp_hdr->checksum = 0;
            icmp_hdr->checksum = calculate_v4_checksum(out_buffer.data(), reply_size);

            const ssize_t bytes_sent{ ::sendto(m_sockfd, out_buffer.data(), reply_size, 0,
                                reinterpret_cast<struct sockaddr*>(&sender_addr), sizeof(sender_addr)) };

            if (bytes_sent < 0) {
                perror("sendto");
            }
            else {
                std::cout << "Sent ICMP echo reply to " << inet_ntoa(sender_addr.sin_addr) << "\n";
            }
            // here was a comment
            // here was a comment
            // here was a comment

        }
    }

    file_rebuilder.save_file();
    std::cout << "saved file, exiting...\n";
    exit(EXIT_SUCCESS);
}
*/

ICMPServer::~ICMPServer()
{
    ::close(m_sockfd);
    std::cout << "ICMP server stopped.\n";
}
