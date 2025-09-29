/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: network_protocol.cc
 * Desc: Custom protocol for transferring files over ICMP echo pings
*/

#include <vector>
#include <cstdint>
#include <span>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <openssl/sha.h>
#include <netinet/ip.h>
#include <arpa/inet.h>

#include "network_protocol.hpp"
#include "file_rebuilder.hpp"

void print_buffer(const std::vector<std::byte>& buffer)
{
    LOG_DEBUG(simple_format("buffer size: ", buffer.size()));

    std::ios old_state(nullptr);
    old_state.copyfmt(std::cout);

    for (const auto& byte : buffer) {
        std::cout << "0x" << std::hex << std::uppercase << std::setfill('0') << std::setw(2) << static_cast<int>(byte);
        std::cout << ' ';
    }
    //std::cout << std::dec << std::nouppercase << std::setfill(' ');
    std::cout << '\n';

    std::cout.copyfmt(old_state);

    std::cout << "| buffer as chars: (";
    for (const auto& byte : buffer) {
        std::cout << static_cast<char>(byte);
    }
    std::cout << ")\n";
}

template <typename T>
void append_bytes(std::vector<std::byte>& out, const T& container)
{
    auto bytes{ std::as_bytes(std::span(container)) };
    out.insert(out.end(), bytes.begin(), bytes.end());
}

void append_bytes(std::vector<std::byte>& out, const void *data, const std::size_t size)
{
    const auto ptr{ static_cast<const std::byte*>(data) };
    out.insert(out.end(), ptr, ptr + size);
}

void append_bytes(std::vector<std::byte>& out, const std::uint8_t value)
{
    append_bytes(out, &value, sizeof(value));
}

void append_bytes(std::vector<std::byte>& out, const std::uint16_t value)
{
    const std::uint16_t net_value{ htons(value) };
    append_bytes(out, &net_value, sizeof(net_value));
}

void append_bytes(std::vector<std::byte>& out, const std::uint32_t value)
{
    const std::uint32_t net_value{ htonl(value) };
    append_bytes(out, &net_value, sizeof(net_value));
}

inline std::uint16_t read_uint16(const std::span<const std::byte> s)
{
    if (s.size() < sizeof(std::uint16_t)) {
        throw std::runtime_error("read_uint16: span too small");
    }
    std::uint16_t val{};
    std::memcpy(&val, s.data(), sizeof(val));
    return ntohs(val);
}

inline std::uint32_t read_uint32(const std::span<const std::byte> s)
{
    if (s.size() < sizeof(std::uint32_t)) {
        throw std::runtime_error("read_uint32: span too small");
    }
    std::uint32_t val{};
    std::memcpy(&val, s.data(), sizeof(val));
    return ntohl(val);
}

namespace ClientSide
{
    enum class MessageType : std::uint8_t { INIT, DATA, FINAL };

    /* INIT message:
     * [
     *  MAGIC (4B)
     *  type (1B, 0=INIT,1=DATA,2=FINAL)
     *  total_chunks (4B)
     *  total_size (4B)
     *  filename_length (2B)
     *  filename (variable)
     * ]
     */
    std::vector<std::byte> build_init_message(const std::uint32_t total_chunks, const std::uint32_t total_size,
                                              const std::uint16_t filename_length, const std::string& filename)
    {
        std::vector<std::byte> buffer{};
        append_bytes(buffer, magic_number);
        append_bytes(buffer, static_cast<std::uint8_t>(MessageType::INIT));
        append_bytes(buffer, total_chunks);
        append_bytes(buffer, total_size);
        append_bytes(buffer, filename_length);
        append_bytes(buffer, filename);
        return buffer;
    }

    /*
     * FILE_DATA will have the length of 1024B subtracted by
     * 14B (ethernet header), 20B (IP header), 8B (ICMP header),
     * 4B (MAGIC), (1B) Type, (4B) chunk num
     * so => 973B data payload (982B data payload total with aux info)
     */

    /* DATA message: */
    /* [ MAGIC (4B) | type=DATA (1B) | chunk_id (4B) | FILE_DATA (973B) ] */
    std::vector<std::byte> build_data_message(const std::uint32_t chunk_id, const std::vector<std::byte>& file_data)
    {
        std::vector<std::byte> buffer{};
        append_bytes(buffer, magic_number);
        append_bytes(buffer, static_cast<std::uint8_t>(MessageType::DATA));
        append_bytes(buffer, chunk_id);
        append_bytes(buffer, file_data);
        return buffer;
    }

    /* FINAL message: */
    /* [ MAGIC (4B) | TYPE=FINAL (1B) | 32B SHA256 hash of transmitted file ] */
    std::vector<std::byte> build_final_message(const std::vector<std::byte>& sha_hash)
    {
        assert(sha_hash.size() == 32);
        std::vector<std::byte> buffer{};
        append_bytes(buffer, magic_number);
        append_bytes(buffer, static_cast<std::uint8_t>(MessageType::FINAL));
        append_bytes(buffer, sha_hash);
        return buffer;
    }

} // namespace ClientSide

namespace ServerSide
{
    void Receiver::process_packet(const std::vector<std::byte>& packet)
    {
        const std::span<const std::byte> s{ packet };

        if (packet.size() < 5) {
            m_state = State::ERROR;
            std::cerr << "Received packet too short\n";
            return;
        }

        if (!check_magic(s)) {
            std::cerr << "Received packet has bad magic number\n";
            m_state = State::ERROR;
            return;
        }

        const auto type{ static_cast<ClientSide::MessageType>(
            std::to_integer<std::uint8_t>(s[4])
        ) };

        switch (type) {
            case ClientSide::MessageType::INIT:
                handle_init(s);
                break;
            case ClientSide::MessageType::DATA:
                handle_data(s);
                break;
            case ClientSide::MessageType::FINAL:
                handle_final(s);
                break;
            default:
                m_state = State::ERROR;
                break;
        }
    }

    [[nodiscard]] bool Receiver::is_complete() const
    {
        return m_state == State::COMPLETED;
    }

    void Receiver::save_file() const
    {
        if (m_rebuilder)
            m_rebuilder->save_file();
    }

    bool Receiver::check_magic(const std::span<const std::byte> s)
    {
        return s.size() >= 4 &&
            std::equal(s.begin(), s.begin() + 4, magic_number.begin());
    }

    void Receiver::handle_init(const std::span<const std::byte> s)
    {
        LOG_INFO("handling init packet");

        if (m_state != State::WAIT_INIT) {
            std::cerr << "Unexpected INIT\n";
            m_state = State::ERROR;
            return;
        }

        if (s.size() < 15) {
            std::cerr << "INIT too short\n";
            m_state = State::ERROR;
            return;
        }

        m_expected_chunks = read_uint32(s.subspan(5, 4));
        m_total_size = read_uint32(s.subspan(9, 4));
        const std::uint16_t fname_len{ read_uint16(s.subspan(13, 2)) };

        if (static_cast<std::uint16_t>(s.size()) < 15 + fname_len) {
            std::cerr << "INIT missing filename\n";
            m_state = State::ERROR;
            return;
        }

        const std::string filename(reinterpret_cast<const char*>(s.subspan(15, fname_len).data()), fname_len);

        m_rebuilder = std::make_unique<FileRebuilder>(filename);
        m_chunk_map.clear();

        std::cerr << "INIT received: file=" << filename
                  << " chunks=" << m_expected_chunks
                  << " size=" << m_total_size << "\n";

        m_state = State::RECEIVING;
    }

    void Receiver::handle_data(const std::span<const std::byte> s)
    {
        LOG_INFO("handling data packet");

        if (m_state != State::RECEIVING) return;
        if (s.size() < 9) return;

        const std::uint32_t chunk_id{ read_uint32(s.subspan(5, 4)) };
        std::vector<std::byte> payload(s.begin() + 9, s.end());

        // chunks are indexed from 1 on the network, so here we subtract one
        if (!m_chunk_map.contains(chunk_id-1)) {
            m_chunk_map[chunk_id-1] = std::move(payload);
        }
    }

    void Receiver::handle_final(const std::span<const std::byte> s)
    {
        LOG_INFO("handling final packet");

        if (m_state != State::RECEIVING) return;
        if (s.size() < 37) return;

        m_expected_sha.assign(s.begin() + 5, s.begin() + 37);

        // rebuild file from ordered chunks
        std::vector<std::byte> reconstructed{};
        reconstructed.reserve(m_total_size);

        for (std::uint32_t i = 0; i < m_expected_chunks; ++i) {
            auto it{ m_chunk_map.find(i) };
            if (it == m_chunk_map.end()) {
                std::cerr << "Missing chunk " << i+1 << "\n";
                m_state = State::ERROR;
                return;
            }
            reconstructed.insert(reconstructed.end(), it->second.begin(), it->second.end());
        }

        // truncate if last chunk had padding
        if (reconstructed.size() > m_total_size) {
            LOG_INFO(simple_format("truncating chunk with length: ", reconstructed.size(), " to: ", m_total_size));
            reconstructed.resize(m_total_size);
        }

        // compute SHA256
        std::vector<std::byte> hash(SHA256_DIGEST_LENGTH);
        SHA256(
            reinterpret_cast<const unsigned char *>(reconstructed.data()),
            reconstructed.size(),
            reinterpret_cast<unsigned char *>(hash.data())
        );

        /*
        std::array<unsigned char, SHA256_DIGEST_LENGTH> actual{};
        SHA256(reinterpret_cast<const unsigned char*>(reconstructed.data()),
               reconstructed.size(),
               actual.data());
        */

        const bool ok{ std::equal(m_expected_sha.begin(), m_expected_sha.end(), hash.begin()) };
        if (ok) {
            m_rebuilder->add_bytes(reconstructed);
            std::cout << "File received OK\n";
            m_state = State::COMPLETED;
        }
        else {
            std::cerr << "SHA256 Hash mismatch\n";
            m_state = State::ERROR;
        }
    }

} // namespace ServerSide
