/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: icmp_server.hh
 * Desc: ICMP response server header
*/

#ifndef ICMP_SERVER_H_
#define ICMP_SERVER_H_

#include <atomic>

class ICMPServer
{
public:
	explicit ICMPServer();
	void run();

	ICMPServer(const ICMPServer &other) = delete;
	ICMPServer operator=(const ICMPServer &other) = delete;
	ICMPServer(ICMPServer &&other) = delete;
	ICMPServer &operator=(ICMPServer &&other) = delete;
	~ICMPServer();

private:
	void listen_ipv4();
	void listen_ipv6();

	int m_sockfd_v4{ -1 };
	int m_sockfd_v6{ -1 };
	std::atomic<bool> m_active_set{ false };
	std::atomic<int> m_active_family{ AF_UNSPEC };
	std::atomic<int> m_active_sock{ -1 };

	std::atomic<bool> m_first_payload_ready{ false };
	std::vector<std::byte> m_first_payload{};
};

#endif
