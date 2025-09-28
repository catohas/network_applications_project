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
#include <netinet/ip.h>
#include <arpa/inet.h>

#include "network_protocol.hpp"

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

}
