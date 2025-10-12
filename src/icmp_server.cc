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
#include <thread>
#include <csignal>
#include <fstream>

#include "icmp_server.hh"
#include "icmp_socket.hh"
#include "file_rebuilder.hh"
#include "defines.hh"
#include "logger.hh"
#include "receiver.hh"
#include "network_protocol.hh"

ICMPServer::ICMPServer()
{
	m_sockfd_v4 = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
	if (m_sockfd_v4 < 0) {
		std::cerr << "Failed to open IPv4 socket\n";
		perror("IPv4 socket");
		exit(EXIT_FAILURE);
	}
	else {
		std::cout << "IPv4 socket opened, listening for ICMP requests...\n";
	}

	m_sockfd_v6 = ::socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
	if (m_sockfd_v6 < 0) {
		std::cerr << "Failed to open IPv6 socket\n";
		perror("IPv6 socket");
		exit(EXIT_FAILURE);
	}
	else {
		std::cout << "IPv6 socket opened, listening for ICMPv6 requests...\n";
	}

}

void ICMPServer::listen_ipv4()
{
	struct sockaddr_in sender_addr{};
	socklen_t addr_len{ sizeof(sender_addr) };
	std::vector<std::byte> buffer(PACKET_SIZE);

	while (!m_active_set.load()) {
		const ssize_t bytes_received{ ::recvfrom(
				m_sockfd_v4,
				buffer.data(),
				buffer.size(),
				0,
				reinterpret_cast<struct sockaddr *>(&sender_addr),
				&addr_len
				) };

		if (bytes_received <= 0)
			continue;
		if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr))
			continue;

		const auto *icmp_req{ reinterpret_cast<struct icmphdr *>(buffer.data() + IP_HEADER_SIZE) };

		if (icmp_req->type == ICMP_ECHO) {
			const std::size_t payload_len{ bytes_received - IP_HEADER_SIZE - sizeof(struct icmphdr) };

			std::vector payload(
					buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr),
					buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr) + payload_len
					);

			if (!m_active_set.exchange(true)) {
				m_active_sock = m_sockfd_v4;
				m_active_family = AF_INET;
				m_first_payload = std::move(payload);
				m_first_payload_ready = true;
				return;
			}
		}

	}
}

void ICMPServer::listen_ipv6()
{
	struct sockaddr_in6 sender_addr{};
	socklen_t addr_len{ sizeof(sender_addr) };
	std::vector<std::byte> buffer(PACKET_SIZE);

	while (!m_active_set.load()) {
		const ssize_t bytes_received{ ::recvfrom(
				m_sockfd_v6,
				buffer.data(),
				buffer.size(),
				0,
				reinterpret_cast<struct sockaddr *>(&sender_addr),
				&addr_len
				) };

		if (bytes_received <= 0)
			continue;
		if (static_cast<std::size_t>(bytes_received) < sizeof(struct icmp6_hdr))
			continue;

		const auto *icmp6_req{ reinterpret_cast<struct icmp6_hdr *>(buffer.data()) };

		if (icmp6_req->icmp6_type == ICMP6_ECHO_REQUEST) {
			const std::size_t payload_len{ bytes_received - sizeof(struct icmp6_hdr) };

			std::vector payload(
					buffer.begin() + sizeof(*icmp6_req),
					buffer.begin() + sizeof(*icmp6_req) + payload_len
					);

			if (!m_active_set.exchange(true)) {
				m_active_sock = m_sockfd_v6;
				m_active_family = AF_INET6;
				m_first_payload = std::move(payload);
				m_first_payload_ready = true;
				return;
			}
		}

	}
}

void ICMPServer::run()
{
	std::thread t4{};
	std::thread t6{};
	if (m_sockfd_v4 >= 0)
		t4 = std::thread(&ICMPServer::listen_ipv4, this);
	if (m_sockfd_v6 >= 0)
		t6 = std::thread(&ICMPServer::listen_ipv6, this);

	while (!m_active_set.load()) {
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	std::cout << "Locked on "
			<< (m_active_family == AF_INET ? "IPv4" : "IPv6")
			<< " ICMP. Closing other socket.\n";

	// close the other socket
	if (m_active_family == AF_INET && m_sockfd_v6 >= 0) {
		::shutdown(m_sockfd_v6, SHUT_RDWR);
		::close(m_sockfd_v6);
		m_sockfd_v6 = -1;
	}
	if (m_active_family == AF_INET6 && m_sockfd_v4 >= 0) {
		::shutdown(m_sockfd_v4, SHUT_RDWR);
		::close(m_sockfd_v4);
		m_sockfd_v4 = -1;
	}

	if (t4.joinable())
		t4.join();
	if (t6.joinable())
		t6.join();

	class ServerSide::Receiver receiver{};
	if (m_first_payload_ready.load() && !m_first_payload.empty()) {
		receiver.process_packet(m_first_payload);
	}

	std::size_t print_step_size = 0;
	const std::size_t expected_message_amount = receiver.get_expected_chunks() + 1; // +1 for final message
	if (expected_message_amount <= 30) {
		std::cout << "Expecting " << expected_message_amount << " ICMP messages, will print every received message\n";
		print_step_size = 1;
	}
	else if (expected_message_amount <= 300) {
		std::cout << "Expecting " << expected_message_amount << " ICMP messages, will print every 10 received messages\n";
		print_step_size = 10;
	}
	else if (expected_message_amount <= 3000) {
		std::cout << "Expecting " << expected_message_amount << " ICMP messages, will print every 100 received messages\n";
		print_step_size = 100;
	}
	else {
		std::cout << "Expecting " << expected_message_amount << " ICMP messages, will print every 1000 received messages\n";
		print_step_size = 1000;
	}

	std::size_t current_icmp_msg_id = 1;

	while (!receiver.is_complete()) {
		struct sockaddr_storage sender_addr{};
		socklen_t addr_len{ sizeof(sender_addr) };
		std::vector<std::byte> buffer(PACKET_SIZE);

		const ssize_t bytes_received = ::recvfrom(
				m_active_sock,
				buffer.data(),
				buffer.size(),
				0,
				reinterpret_cast<struct sockaddr *>(&sender_addr),
				&addr_len
				);

		if (bytes_received <= 0) {
			perror("error when receiving (recvfrom)");
			continue;
		}

		if (m_active_family == AF_INET) {

			if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr)) {
				std::cerr << "Received bytes too short for IPv4 ICMP\n";
				continue;
			}

			const auto *icmp_req{ reinterpret_cast<struct icmphdr *>(buffer.data() + IP_HEADER_SIZE) };

			if (icmp_req->type == ICMP_ECHO) {

				if (current_icmp_msg_id % print_step_size == 0) {
					std::cout << "IPv4 echo received (" << bytes_received << "B) (payload length="
							<< (bytes_received - IP_HEADER_SIZE - sizeof(*icmp_req))
							<< ") (" << current_icmp_msg_id << '/' << expected_message_amount << ")\n";
				}

				const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - IP_HEADER_SIZE - sizeof(struct icmphdr) };
				std::vector payload(
						buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr),
						buffer.begin() + IP_HEADER_SIZE + sizeof(struct icmphdr) + payload_len
						);

				receiver.process_packet(payload);
			}

		}
		else if (m_active_family == AF_INET6) {

			if (static_cast<std::size_t>(bytes_received) < sizeof(struct icmp6_hdr)) {
				std::cerr << "Too short for IPv6 ICMP\n";
				continue;
			}

			const auto *icmp6_req{ reinterpret_cast<struct icmp6_hdr *>(buffer.data()) };

			if (icmp6_req->icmp6_type == ICMP6_ECHO_REQUEST) {

				if (current_icmp_msg_id % print_step_size == 0) {
					std::cout << "IPv6 echo received (" << bytes_received << "B) (payload length="
							<< (bytes_received - sizeof(*icmp6_req))
							<< ")\n";
				}

				const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - sizeof(struct icmp6_hdr) };
				std::vector payload(
						buffer.begin() + sizeof(struct icmp6_hdr),
						buffer.begin() + sizeof(struct icmp6_hdr) + payload_len
						);

				receiver.process_packet(payload);
			}
		}

		current_icmp_msg_id++;
	}

	receiver.save_file();
	std::cout << "File (" << receiver.get_filename() << ") saved. Exiting...\n";

	/*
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
				reinterpret_cast<struct sockaddr *>(&sender_addr),
				&addr_len
				) };

		if (bytes_received <= 0) {
			continue;
		}

		if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr)) {
			std::cerr << "Received less than IP + ICMP header, ignoring...\n";
			continue;
		}

		const auto *icmp_req{ reinterpret_cast<struct icmphdr *>(buffer.data() + IP_HEADER_SIZE) };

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
	*/

}

ICMPServer::~ICMPServer()
{
	if (m_sockfd_v4 >= 0)
		::close(m_sockfd_v4);
	if (m_sockfd_v6 >= 0)
		::close(m_sockfd_v6);
	std::cout << "ICMP server stopped.\n";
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
