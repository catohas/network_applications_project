/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: icmp_socket.cc
 * Desc: ICMP wrapper around the socket API with useful utility methods
*/

#include <algorithm>
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <cstring>
#include <variant>
#include <ranges>

#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/ip_icmp.h>
#include <netinet/icmp6.h>
#include <netinet/ip.h>
#include <netinet/ip6.h>

#include "logger.hpp"
#include "icmp_socket.hpp"

ICMPSocket::ICMPSocket(const std::string& hostname)
     : m_sockfd{ -1 },
       m_sequence_num{ 1 }
{
    this->resolve_hostname(hostname);

    if (m_sockaddr.ss_family == AF_INET) {
        LOG_INFO("Trying to create AF_INET socket");
        m_sockfd = ::socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
        m_ipver = IPVersion::V4;
    }
    else if (m_sockaddr.ss_family == AF_INET6) {
        LOG_INFO("Trying to create AF_INET6 socket");
        m_sockfd = ::socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
        m_ipver = IPVersion::V6;

        if (m_sockfd != -1) {
            // connect the raw socket to the destination so the kernel
            // picks the right source address before the first sendto()
            if (::connect(m_sockfd, reinterpret_cast<const sockaddr*>(&m_sockaddr), sizeof(sockaddr_in6)) < 0) {
                perror("connect() failed");
                throw std::runtime_error("Failed to connect IPv6 raw socket");
            }
            else {
                LOG_INFO("Connected IPv6 raw socket to destination");
            }
        }

    }
    else {
        std::cerr << "IP version not defined while creating ICMP socket\n";
        exit(EXIT_FAILURE);
    }

    if (m_sockfd == -1) {
        std::cerr << "Failed to create socket (raw socket requires root)\n";
        exit(EXIT_FAILURE);
    }

    LOG_INFO(simple_format("Created socket, sockfd: ", m_sockfd));
}

[[nodiscard]] std::uint16_t ICMPSocket::calculate_v6_checksum(const V6_PingPacket& packet, const struct in6_addr& src_addr, const struct in6_addr& dst_addr)
{
    struct {
        struct in6_addr src;
        struct in6_addr dst;
        std::uint32_t length;
        std::uint8_t zero[3];
        std::uint8_t next_header;
    } pseudo_hdr{};

    pseudo_hdr.src = src_addr;
    pseudo_hdr.dst = dst_addr;
    pseudo_hdr.length = htonl(sizeof(packet.header) + packet.payload.size());
    pseudo_hdr.zero[0] = pseudo_hdr.zero[1] = pseudo_hdr.zero[2] = 0;
    pseudo_hdr.next_header = IPPROTO_ICMPV6; // 58

    // flatten into temporary buffer
    std::vector<std::uint8_t> buf{};
    buf.reserve(sizeof(pseudo_hdr) + sizeof(packet.header) + packet.payload.size());

    // pseudo-header
    buf.insert(buf.end(),
               reinterpret_cast<const std::uint8_t*>(&pseudo_hdr),
               reinterpret_cast<const std::uint8_t*>(&pseudo_hdr) + sizeof(pseudo_hdr));

    // icmp6 header
    buf.insert(buf.end(),
               reinterpret_cast<const std::uint8_t*>(&packet.header),
               reinterpret_cast<const std::uint8_t*>(&packet.header) + sizeof(packet.header));

    // payload
    buf.insert(buf.end(),
               reinterpret_cast<const std::uint8_t*>(packet.payload.data()),
               reinterpret_cast<const std::uint8_t*>(packet.payload.data()) + packet.payload.size());

    std::uint32_t sum{ 0 };
    auto *data{ reinterpret_cast<const std::uint16_t*>(buf.data()) };
    const std::size_t num_words{ buf.size() / 2 };

    for (std::size_t i{ 0 }; i < num_words; ++i) {
        sum += ntohs(data[i]);
        if (sum & 0x10000) {
            sum = (sum & 0xFFFF) + 1;
        }
    }

    if (buf.size() % 2 == 1) { // odd byte left
        sum += buf.back() << 8;
        if (sum & 0x10000) {
            sum = (sum & 0xFFFF) + 1;
        }
    }

    return htons(~sum & 0xFFFF);
}

[[nodiscard]] std::uint16_t ICMPSocket::calculate_v4_checksum(const PingPacket& packet)
{
    std::uint32_t sum{ 0 };

    // checksum over ICMP header
    const auto *hdr{ reinterpret_cast<const std::uint16_t*>(&packet.header) };
    std::size_t hdr_len{ sizeof(packet.header) };

    for (; hdr_len > 1; hdr_len -= 2) {
        sum += *hdr++;
    }
    if (hdr_len == 1) { // odd byte left
        sum += *reinterpret_cast<const std::uint8_t*>(hdr);
    }

    // checksum over payload
    const auto *data{ reinterpret_cast<const std::uint16_t*>(packet.payload.data()) };
    std::size_t data_len{ packet.payload.size() };

    for (; data_len > 1; data_len -= 2) {
        sum += *data++;
    }
    if (data_len == 1) {
        sum += *reinterpret_cast<const std::uint8_t*>(data);
    }

    // fold to 16 bits
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return static_cast<std::uint16_t>(~sum);
}

[[nodiscard]] struct PingPacket ICMPSocket::build_icmp_packet(const std::vector<std::byte>& data) const
{
    struct PingPacket icmp_packet{};
    icmp_packet.header.type = ICMP_ECHO;
    icmp_packet.header.un.echo.id = static_cast<std::uint16_t>(getpid());
    icmp_packet.header.un.echo.sequence = htons(m_sequence_num);
    std::ranges::copy(data.begin(), data.end(), std::back_inserter(icmp_packet.payload));
    icmp_packet.header.checksum = ICMPSocket::calculate_v4_checksum(icmp_packet);
    return icmp_packet;
}

[[nodiscard]] struct V6_PingPacket ICMPSocket::build_icmp6_packet(const std::vector<std::byte>& data, const in6_addr& dst_addr) const
{
    struct V6_PingPacket icmp6_packet{};

    // Fill ICMPv6 Echo Request header
    icmp6_packet.header.icmp6_type = ICMP6_ECHO_REQUEST;
    icmp6_packet.header.icmp6_code = 0;
    icmp6_packet.header.icmp6_cksum = 0;
    icmp6_packet.header.icmp6_id = static_cast<std::uint16_t>(getpid());
    icmp6_packet.header.icmp6_seq = htons(m_sequence_num);

    // Copy payload
    std::ranges::copy(data.begin(), data.end(), std::back_inserter(icmp6_packet.payload));

    // === Get source address chosen by kernel ===
    struct sockaddr_in6 src_sockaddr{};
    socklen_t len{ sizeof(src_sockaddr) };
    if (getsockname(m_sockfd, reinterpret_cast<sockaddr*>(&src_sockaddr), &len) < 0) {
        throw std::runtime_error("getsockname() failed: " + std::string(strerror(errno)));
    }

    const struct in6_addr& src_addr = src_sockaddr.sin6_addr;

    icmp6_packet.header.icmp6_cksum = ICMPSocket::calculate_v6_checksum(icmp6_packet, src_addr, dst_addr);

    return icmp6_packet;
}

enum IPVersion ICMPSocket::get_ip_version() const
{
    return m_ipver;
}

void ICMPSocket::send(const void *data, const std::size_t size) const
{
    ssize_t result{ -1 };

    if (m_ipver == IPVersion::V6) {
        result = ::send(m_sockfd, data, size, 0);
    }
    else {
        result = ::sendto(m_sockfd, data, size, 0, reinterpret_cast<const sockaddr*>(&m_sockaddr), sizeof(m_sockaddr));
    }

    if (result == -1) {
        perror("::send() / ::sendto() failed");
        throw std::runtime_error(simple_format("failed to send packet to address: ", m_readable_hostname));
    }
    else {
        LOG_INFO(simple_format("Sent ", result, " bytes to ", m_readable_hostname));
    }
}

void ICMPSocket::receive(const std::size_t bytes)
{
    m_receive_buffer.resize(bytes);
    const ssize_t bytes_received{ ::recvfrom(m_sockfd, m_receive_buffer.data(), m_receive_buffer.size(), 0, nullptr, nullptr) };
    if (bytes_received <= 0) {
        std::cerr << "error: received 0 bytes\n";
        return;
    }
    m_receive_buffer.resize(static_cast<std::size_t>(bytes_received));
}

/*[[nodiscard]] bool ICMPSocket::check_reply(
    const PingPacket& sent,
    const PingPacket& received,
    int expected_id,
    uint16_t expected_seq) noexcept
{
    if (received.header.type != ICMP_ECHOREPLY) {
        return false;
    }
    if (received.header.code != 0) {
        return false;
    }
    if (received.header.un.echo.id != expected_id) {
        return false;
    }
    if (ntohs(received.header.un.echo.sequence) != expected_seq) {
        return false;
    }
    if (std::memcmp(sent.payload.data(),
                    received.payload.data(),
                    icmp_payload_size) != 0)
    {
        return false;
    }
    return true;
}*/

[[nodiscard]] bool ICMPSocket::check_v4_reply(const PingPacket& sent, const PingPacket& received)
{
    if (received.header.type != ICMP_ECHOREPLY) {
        LOG_WARN(simple_format("received.header.type != ICMP_ECHOREPLY"));
        LOG_DEBUG(simple_format("received.header.type == ", received.header.type));
        return false;
    }
    if (received.header.code != 0) {
        LOG_WARN("received.header.code != 0)");
        return false;
    }
    if (received.header.un.echo.id != sent.header.un.echo.id) {
        LOG_WARN(simple_format("received.header.un.echo.id != sent.header.un.echo.id (", received.header.un.echo.id, " != ", sent.header.un.echo.id, ")"));
        return false;
    }
    if (sent.payload.size() != received.payload.size()) {
        LOG_WARN("sent.payload.size() != received.payload.size()");
        return false;
    }
    if (sent.payload != received.payload) {
        LOG_WARN("sent.payload != received.payload)");
        return false;
    }
    return true;
}

[[nodiscard]] bool ICMPSocket::check_v6_reply(const V6_PingPacket& sent, const V6_PingPacket& received)
{
    if (received.header.icmp6_type != ICMP6_ECHO_REPLY) {
        LOG_WARN(simple_format("received.header.icmp6_type != ICMP6_ECHO_REPLY"));
        LOG_DEBUG(simple_format("received.header.icmp6_type == ", received.header.icmp6_type));
        return false;
    }
    if (received.header.icmp6_code != 0) {
        LOG_WARN("received.header.code != 0)");
        return false;
    }
    if (received.header.icmp6_id != sent.header.icmp6_id) {
        LOG_WARN(simple_format("received.header.icmp6_id != sent.header.icmp6_id (", received.header.icmp6_id, " != ", sent.header.icmp6_id, ")"));
        return false;
    }
    if (sent.payload.size() != received.payload.size()) {
        LOG_WARN("sent.payload.size() != received.payload.size()");
        return false;
    }
    if (sent.payload != received.payload) {
        LOG_WARN("sent.payload != received.payload)");
        return false;
    }
    return true;
}

void ICMPSocket::ping(const std::vector<std::byte>& data)
{
    using namespace std::chrono_literals;
    constexpr std::chrono::milliseconds timeout{ 2500ms };
    const auto deadline{ std::chrono::steady_clock::now() + timeout };

    /*
    constexpr int ttl{ 64 };
    if (setsockopt(m_sockfd, SOL_IP, IP_TTL, &ttl, sizeof(ttl)) == -1) {
        std::cerr << "Failed to set socket TTL option\n";
        exit(EXIT_FAILURE);
    }
    */

    /*
    int val{ IP_PMTUDISC_DONT };
    if (setsockopt(m_sockfd, IPPROTO_IP, IP_MTU_DISCOVER, &val, sizeof(val)) == -1) {
        std::cerr << "Failed to set socket fragmentation option\n";
        exit(EXIT_FAILURE);
    }
    */

    constexpr int total_ms{ timeout.count() };
    constexpr int seconds{ total_ms / 1000 };
    constexpr int useconds{ (total_ms - (seconds * 1000)) * 1000 };
    struct timeval tv_out{};
    tv_out.tv_sec = seconds;
    tv_out.tv_usec = useconds;
    if (setsockopt(m_sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv_out, sizeof(tv_out)) == -1) {
        std::cerr << "Failed to set socket timeout\n";
        exit(EXIT_FAILURE);
    }

    std::variant<PingPacket, V6_PingPacket> sent_packet{};

    if (m_ipver == IPVersion::V4) {
        const struct PingPacket packet{ this->build_icmp_packet(data) };
        std::vector<std::byte> data_to_send(sizeof(struct icmphdr) + packet.payload.size());
        // ICMP header + custom data payload, Ethernet and IP headers get filled automatically
        std::memcpy(data_to_send.data(), &packet.header, sizeof(struct icmphdr));
        std::memcpy(data_to_send.data() + sizeof(struct icmphdr), packet.payload.data(), packet.payload.size());
        this->send(data_to_send.data(), data_to_send.size());
        sent_packet = packet;
    }
    else if (m_ipver == IPVersion::V6) {
        const struct V6_PingPacket packet{ this->build_icmp6_packet(data, reinterpret_cast<const struct sockaddr_in6*>(&m_sockaddr)->sin6_addr) };
        std::vector<std::byte> data_to_send(sizeof(struct icmp6_hdr) + packet.payload.size());
        std::memcpy(data_to_send.data(), &packet.header, sizeof(struct icmp6_hdr));
        std::memcpy(data_to_send.data() + sizeof(struct icmp6_hdr), packet.payload.data(), packet.payload.size());
        this->send(data_to_send.data(), data_to_send.size());
        sent_packet = packet;
    }
    const auto start_time{ std::chrono::steady_clock::now() };
    ++m_sequence_num;
    
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::size_t expected_bytes_to_receive{ 0 };
        if (m_ipver == IPVersion::V4) {
            expected_bytes_to_receive = IP_HEADER_SIZE + sizeof(struct icmphdr) + std::get<struct PingPacket>(sent_packet).payload.size();
        }
        else if (m_ipver == IPVersion::V6) {
            expected_bytes_to_receive = IP_HEADER_SIZE + sizeof(struct icmp6_hdr) + std::get<struct V6_PingPacket>(sent_packet).payload.size();
        }

        // We get back the IP header (20 bytes (V4), 40 bytes (V6) + ICMP/ICMPV6 header (8 bytes) + rest of our payload
        this->receive(expected_bytes_to_receive);

        const auto end_time{ std::chrono::steady_clock::now() };
        const auto duration{ std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(end_time - start_time) };

        // this->receive resizes m_receive_buffer so this will always be true
        if (m_receive_buffer.size() == expected_bytes_to_receive) {

            //struct iphdr ip_header{};
            if (m_ipver == IPVersion::V4) {
                struct PingPacket received_packet{};
                const std::size_t payload_len{ expected_bytes_to_receive - IP_HEADER_SIZE - sizeof(struct icmphdr) };
                received_packet.payload.resize(payload_len);
                std::memcpy(&received_packet.header, &m_receive_buffer[IP_HEADER_SIZE], sizeof(struct icmphdr));
                std::memcpy(received_packet.payload.data(), &m_receive_buffer[IP_HEADER_SIZE + sizeof(struct icmphdr)], payload_len);

                if (ICMPSocket::check_v4_reply(std::get<struct PingPacket>(sent_packet), received_packet)) {
                    //std::cout << "received_packet.header.un.frag.mtu: " << ntohs(received_packet.header.un.frag.mtu) << '\n';
                    //std::cout << "received_packet.header.un.echo.id: " << ntohs(received_packet.header.un.echo.id) << '\n';
                    std::cout << "received_packet.header.un.echo.sequence: " << ntohs(received_packet.header.un.echo.sequence) << '\n';

                    //std::cout << "received reply from: " << address << " time " << duration.count() << "ms\n";
                    std::cout << "received reply from: " << m_readable_hostname << " time " << duration.count() << "ms\n";

                    //std::cout << "seq id of reply " << ntohs(result.header.un.echo.sequence) << '\n';
                    return;
                }
                else {
                    std::cout << "received unrelated message, containing " << m_receive_buffer.size() << " bytes with response id " << received_packet.header.un.echo.id << '\n';
                    return;
                }

            }
            else if (m_ipver == IPVersion::V6) {
                struct V6_PingPacket received_packet{};
                const std::size_t payload_len{ expected_bytes_to_receive - IP6_HEADER_SIZE - sizeof(struct icmp6_hdr) };
                received_packet.payload.resize(payload_len);
                std::memcpy(&received_packet.header, &m_receive_buffer[IP6_HEADER_SIZE], sizeof(struct icmp6_hdr));
                std::memcpy(received_packet.payload.data(), &m_receive_buffer[IP6_HEADER_SIZE + sizeof(struct icmp6_hdr)], payload_len);

                if (ICMPSocket::check_v6_reply(std::get<struct V6_PingPacket>(sent_packet), received_packet)) {
                    std::cout << "received reply from: " << m_readable_hostname << " time " << duration.count() << "ms\n";
                    return;
                }
                else {
                    std::cout << "received unrelated message, containing " << m_receive_buffer.size() << " bytes with response id " << received_packet.header.icmp6_id << '\n';
                    return;
                }
            }

            //struct PingPacket received_packet{};

            //const std::size_t payload_len{ expected_bytes_to_receive - IP_HEADER_SIZE - sizeof(struct icmphdr) };
            //received_packet.payload.resize(payload_len);

            //std::memcpy(&ip_header, m_receive_buffer.data(), sizeof(struct iphdr));

            //std::memcpy(&received_packet.header, &m_receive_buffer[IP_HEADER_SIZE], sizeof(struct icmphdr));
            //std::memcpy(received_packet.payload.data(), &m_receive_buffer[IP_HEADER_SIZE + sizeof(struct icmphdr)], payload_len);

            /*std::uint16_t reply_id  = result.header.un.echo.id;
            std::uint16_t reply_seq = ntohs(result.header.un.echo.sequence);*/

            /*if (result.header.type == ICMP_ECHOREPLY &&
                result.header.code == 0 &&
                reply_id == getpid() &&
                reply_seq == m_sequence_num)
            {
                std::cout << "received reply from: " << address
                          << " time " << duration.count() << "ms\n";
                std::cout << "seq id of reply " << reply_seq << '\n';
                return;
            }
            else {
                continue;
            }*/

            /*
            if (ICMPSocket::check_reply(sent_packet, received_packet)) {
                //std::cout << "received_packet.header.un.frag.mtu: " << ntohs(received_packet.header.un.frag.mtu) << '\n';
                //std::cout << "received_packet.header.un.echo.id: " << ntohs(received_packet.header.un.echo.id) << '\n';
                std::cout << "received_packet.header.un.echo.sequence: " << ntohs(received_packet.header.un.echo.sequence) << '\n';

                //std::cout << "received reply from: " << address << " time " << duration.count() << "ms\n";
                std::cout << "received reply from: " << m_readable_hostname << " time " << duration.count() << "ms\n";

                //std::cout << "seq id of reply " << ntohs(result.header.un.echo.sequence) << '\n';
                return;
            }
            else {
                std::cout << "received unrelated message, containing " << m_receive_buffer.size() << " bytes with response id " << received_packet.header.un.echo.id << '\n';
                return;
            }
            */
        }
    }

    //std::cout << "ping to address " << address << " timed out, failed to receive response after " << timeout.count() << "ms\n";
    std::cout << "ping to address " << m_readable_hostname << " timed out, failed to receive response after " << timeout.count() << "ms\n";
}

ICMPSocket::~ICMPSocket()
{
    ::close(m_sockfd);
    LOG_INFO("Closed socket!");
}
