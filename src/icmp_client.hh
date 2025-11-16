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

/**
 * @brief IPv4 ICMP echo packet structure.
 */
struct PingPacket
{
	struct icmphdr header{};
	std::vector<std::byte> payload{};
};

/**
 * @brief IPv6 ICMPv6 echo packet structure.
 */
struct V6_PingPacket
{
	struct icmp6_hdr header{};
	std::vector<std::byte> payload{};
};

/**
 * @brief IP protocol version enumeration.
 */
enum class IPVersion { Undefined, V4, V6 };

/**
 * @brief ICMP client for sending echo requests with custom payloads.
 *
 * This class handles both IPv4 (ICMP) and IPv6 (ICMPv6) echo requests,
 * automatically detecting the protocol version based on hostname resolution.
 */
class ICMPClient
{
public:
	/**
	 * @brief Constructs an ICMP client and resolves the target hostname.
	 * @param hostname Target hostname or IP address (IPv4/IPv6)
	 * @throws std::runtime_error if hostname resolution or socket creation fails
	 */
	explicit ICMPClient(const std::string &hostname);

	/**
	 * @brief Sends an ICMP echo request with the specified data payload.
	 * @param data Payload data to include in the ICMP packet
	 */
	void ping(const std::vector<std::byte> &data);

	/**
	 * @brief Gets the detected IP protocol version.
	 * @return IPVersion enum indicating IPv4 or IPv6
	 */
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
