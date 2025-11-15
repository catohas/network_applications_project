/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: icmp_client.hh
 * Desc: ICMP client header
*/

#ifndef ICMP_CLIENT_H_
#define ICMP_CLIENT_H_

#include <string>
#include <vector>
#include <netinet/ip_icmp.h>
#include <netinet/icmp6.h>
#include <cstdint>

#include "defines.hh"

constexpr std::size_t icmp_payload_size{ PACKET_SIZE - ETHERNET_HEADER_SIZE - IP_HEADER_SIZE - ICMP_HEADER_SIZE };

struct PingPacket
{
	struct icmphdr header{};
	std::vector<std::byte> payload{};
};

struct V6_PingPacket
{
	struct icmp6_hdr header{};
	std::vector<std::byte> payload{};
};

enum class IPVersion { Undefined, V4, V6 };

class ICMPClient
{
public:
	explicit ICMPClient(const std::string &hostname);
	void ping(const std::vector<std::byte> &data);
	[[nodiscard]] enum IPVersion get_ip_version() const;

	ICMPClient(const ICMPClient &other) = delete;
	ICMPClient operator=(const ICMPClient &other) = delete;
	ICMPClient(ICMPClient &&other) = delete;
	ICMPClient &operator=(ICMPClient &&other) = delete;
	~ICMPClient();

private:
	void resolve_hostname(const std::string &hostname);
	void send(const void *data, const std::size_t size) const;
	void receive(const std::size_t bytes);
	[[nodiscard]] struct PingPacket build_icmp_packet(const std::vector<std::byte> &data) const;
	[[nodiscard]] struct V6_PingPacket build_icmp6_packet(const std::vector<std::byte> &data, const in6_addr &dst_addr) const;
	[[nodiscard]] static bool check_v4_reply(const PingPacket &sent, const PingPacket &received);
	[[nodiscard]] static bool check_v6_reply(const V6_PingPacket &sent, const V6_PingPacket &received);
	[[nodiscard]] static std::uint16_t calculate_v4_checksum(const struct PingPacket &packet);
	[[nodiscard]] static std::uint16_t calculate_v6_checksum(const V6_PingPacket &packet, const struct in6_addr &src_addr, const struct in6_addr &dst_addr);

	int m_sockfd{ -1 };
	std::uint16_t m_sequence_num{ 1 };
	std::string m_readable_hostname{};
	struct sockaddr_storage m_sockaddr{};
	std::vector<std::byte> m_receive_buffer{};
	enum IPVersion m_ipver{ IPVersion::Undefined };
};

#endif
