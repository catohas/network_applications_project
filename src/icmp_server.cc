/*
 * VUT FIT (2025/2026) Winter semester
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
#include "icmp_client.hh"
#include "file_rebuilder.hh"
#include "defines.hh"
#include "logger.hh"
#include "packet_receiver.hh"
#include "icmp_ftp.hh"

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

		if (bytes_received <= 0) {
			continue;
		}
		if (static_cast<std::size_t>(bytes_received) < IP_HEADER_SIZE + sizeof(struct icmphdr)) {
			continue;
		}

		const auto *icmp_req{ reinterpret_cast<struct icmphdr *>(buffer.data() + IP_HEADER_SIZE) };

		if (icmp_req->type == ICMP_ECHO) {
			const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - IP_HEADER_SIZE - sizeof(struct icmphdr) };

			std::vector payload(
					buffer.begin() + static_cast<std::ptrdiff_t>(IP_HEADER_SIZE + sizeof(struct icmphdr)),
					buffer.begin() + static_cast<std::ptrdiff_t>(IP_HEADER_SIZE + sizeof(struct icmphdr) + payload_len)
					);

			// first valid echo request wins, mark this socket as active and save its payload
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

		if (bytes_received <= 0) {
			continue;
		}
		if (static_cast<std::size_t>(bytes_received) < sizeof(struct icmp6_hdr)) {
			continue;
		}

		const auto *icmp6_req{ reinterpret_cast<struct icmp6_hdr *>(buffer.data()) };

		if (icmp6_req->icmp6_type == ICMP6_ECHO_REQUEST) {
			const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - sizeof(struct icmp6_hdr) };

			std::vector payload(
					buffer.begin() + static_cast<std::ptrdiff_t>(sizeof(*icmp6_req)),
					buffer.begin() + static_cast<std::ptrdiff_t>(sizeof(*icmp6_req) + payload_len)
					);

			// first valid echo request wins, mark this socket as active and save its payload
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
	std::thread ipv4_thread{};
	std::thread ipv6_thread{};
	if (m_sockfd_v4 >= 0) {
		ipv4_thread = std::thread(&ICMPServer::listen_ipv4, this);
	}
	if (m_sockfd_v6 >= 0) {
		ipv6_thread = std::thread(&ICMPServer::listen_ipv6, this);
	}

	// wait for either listener to receive the first valid packet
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

	if (ipv4_thread.joinable()) {
		ipv4_thread.join();
	}
	if (ipv6_thread.joinable()) {
		ipv6_thread.join();
	}

	class ServerSide::Receiver receiver{};
	if (m_first_payload_ready.load() && !m_first_payload.empty()) {
		receiver.process_packet(m_first_payload);
	}

	// adapt print frequency to avoid spam with large transfers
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
					buffer.begin() + static_cast<std::ptrdiff_t>(IP_HEADER_SIZE + sizeof(struct icmphdr)),
					buffer.begin() + static_cast<std::ptrdiff_t>(IP_HEADER_SIZE + sizeof(struct icmphdr) + payload_len)
					);

			receiver.process_packet(payload);
		}

	}
	if (m_active_family == AF_INET6) {

		if (static_cast<std::size_t>(bytes_received) < sizeof(struct icmp6_hdr)) {
			std::cerr << "Too short for IPv6 ICMP\n";
			continue;
		}

		const auto *icmp6_req{ reinterpret_cast<struct icmp6_hdr *>(buffer.data()) };

		if (icmp6_req->icmp6_type == ICMP6_ECHO_REQUEST) {

			if (current_icmp_msg_id % print_step_size == 0) {
				std::cout << "IPv6 echo received (" << bytes_received << "B) (payload length="
						<< (bytes_received - sizeof(*icmp6_req))
						<< ") (" << current_icmp_msg_id << '/' << expected_message_amount << ")\n";
			}

			const std::size_t payload_len{ static_cast<std::size_t>(bytes_received) - sizeof(struct icmp6_hdr) };
			std::vector payload(
					buffer.begin() + static_cast<std::ptrdiff_t>(sizeof(struct icmp6_hdr)),
					buffer.begin() + static_cast<std::ptrdiff_t>(sizeof(struct icmp6_hdr) + payload_len)
					);

				receiver.process_packet(payload);
			}
		}

		current_icmp_msg_id++;
	}

	receiver.save_file();
	std::cout << "File (" << receiver.get_filename() << ") saved. Exiting...\n";

}

ICMPServer::~ICMPServer()
{
	if (m_sockfd_v4 >= 0) {
		::close(m_sockfd_v4);
	}
	if (m_sockfd_v6 >= 0) {
		::close(m_sockfd_v6);
	}
	std::cout << "ICMP server stopped.\n";
}
