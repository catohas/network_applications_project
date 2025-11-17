/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: icmp_ftp.cc
 * Desc: Custom protocol for transferring files over ICMP echo pings
*/

#include <algorithm>
#include <vector>
#include <span>
#include <cassert>
#include <cstdint>
#include <netinet/ip.h>

#include "icmp_ftp.hh"
#include "encryption.hh"
#include "utils.hh"

namespace ClientSide
{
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
	[[nodiscard]] std::vector<std::byte> build_init_message(const std::uint32_t total_chunks, const std::uint32_t total_size,
	                                                        const std::uint16_t filename_length, const std::string &filename)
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
	 * 4B (MAGIC), (1B) Type, (4B) chunk id
	 * so => ~973B data payload (~982B data payload total with aux info) (the encryption of the data means it may vary slightly)
	 */

	/* DATA message: */
	/* [ MAGIC (4B) | type=DATA (1B) | chunk_id (4B) | FILE_DATA (~973B) ] */
	[[nodiscard]] std::vector<std::byte> build_data_message(const std::uint32_t chunk_id, const std::vector<std::byte> &file_data)
	{
		std::vector<std::byte> buffer{};
		append_bytes(buffer, magic_number);
		append_bytes(buffer, static_cast<std::uint8_t>(MessageType::DATA));
		append_bytes(buffer, chunk_id);
		append_bytes(buffer, aes_encrypt(file_data));
		return buffer;
	}

	/* FINAL message: */
	/* [ MAGIC (4B) | TYPE=FINAL (1B) | 32B SHA256 hash of transmitted file ] */
	[[nodiscard]] std::vector<std::byte> build_final_message(const std::vector<std::byte> &sha_hash)
	{
		assert(sha_hash.size() == 32);
		std::vector<std::byte> buffer{};
		append_bytes(buffer, magic_number);
		append_bytes(buffer, static_cast<std::uint8_t>(MessageType::FINAL));
		append_bytes(buffer, sha_hash);
		return buffer;
	}
} // namespace ClientSide
