/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: utils.hh
 * Desc: Utility functions
*/

#ifndef UTILS_H_
#define UTILS_H_

#include <vector>
#include <span>
#include <arpa/inet.h>
#include <openssl/sha.h>
#include <cstring>

[[nodiscard]] inline std::vector<std::byte> sha256_bytes(const std::vector<std::byte> &data)
{
	std::vector<std::byte> hash(SHA256_DIGEST_LENGTH);
	SHA256(reinterpret_cast<const unsigned char *>(data.data()), data.size(), reinterpret_cast<unsigned char *>(hash.data()));
	return hash;
}

// read 16-bit value from byte span, convert from network to host byte order
[[nodiscard]] inline std::uint16_t read_uint16(const std::span<const std::byte> s)
{
	if (s.size() < sizeof(std::uint16_t)) {
		throw std::runtime_error("read_uint16: span too small");
	}
	std::uint16_t val{};
	std::memcpy(&val, s.data(), sizeof(val));
	return ntohs(val);
}

// read 32-bit value from byte span, convert from network to host byte order
[[nodiscard]] inline std::uint32_t read_uint32(const std::span<const std::byte> s)
{
	if (s.size() < sizeof(std::uint32_t)) {
		throw std::runtime_error("read_uint32: span too small");
	}
	std::uint32_t val{};
	std::memcpy(&val, s.data(), sizeof(val));
	return ntohl(val);
}

template <typename T>
void append_bytes(std::vector<std::byte> &out, const T &container)
{
	auto bytes{ std::as_bytes(std::span(container)) };
	out.insert(out.end(), bytes.begin(), bytes.end());
}

inline void append_bytes(std::vector<std::byte> &out, const void *data, const std::size_t size)
{
	const auto *const ptr{ static_cast<const std::byte *>(data) };
	out.insert(out.end(), ptr, ptr + size);
}

inline void append_bytes(std::vector<std::byte> &out, const std::uint8_t value)
{
	const auto *const ptr{ reinterpret_cast<const std::byte *>(&value) };
	out.insert(out.end(), ptr, ptr + sizeof(value));
}

inline void append_bytes(std::vector<std::byte> &out, const std::uint16_t value)
{
	// convert to network byte order before appending
	const std::uint16_t net_value{ htons(value) };
	const auto *const ptr{ reinterpret_cast<const std::byte *>(&net_value) };
	out.insert(out.end(), ptr, ptr + sizeof(net_value));
}

inline void append_bytes(std::vector<std::byte> &out, const std::uint32_t value)
{
	// convert to network byte order before appending
	const std::uint32_t net_value{ htonl(value) };
	const auto *const ptr{ reinterpret_cast<const std::byte *>(&net_value) };
	out.insert(out.end(), ptr, ptr + sizeof(net_value));
}

#endif
