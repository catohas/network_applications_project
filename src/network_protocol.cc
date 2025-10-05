/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: network_protocol.cc
 * Desc: Custom protocol for transferring files over ICMP echo pings
*/

#include <algorithm>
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

#include "network_protocol.hh"
#include "file_rebuilder.hh"
#include "utils.hh"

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
	 * so => 973B data payload (982B data payload total with aux info)
	 */

	/* DATA message: */
	/* [ MAGIC (4B) | type=DATA (1B) | chunk_id (4B) | FILE_DATA (973B) ] */
	std::vector<std::byte> build_data_message(const std::uint32_t chunk_id, const std::vector<std::byte> &file_data)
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
	std::vector<std::byte> build_final_message(const std::vector<std::byte> &sha_hash)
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
	void Receiver::process_packet(const std::vector<std::byte> &packet)
	{
		const std::span s{ packet };

		if (packet.size() < 5) {
			m_error_msg = "Received packet too short\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		if (!check_magic(s)) {
			m_error_msg = "Received packet has bad magic number\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		const auto type{ static_cast<ClientSide::MessageType>(std::to_integer<std::uint8_t>(s[4])) };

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
				this->handle_error_state();
		}
	}

	[[nodiscard]] bool Receiver::is_complete() const
	{
		return m_state == State::COMPLETED;
	}

	void Receiver::save_file() const
	{
		if (m_rebuilder) {
			m_rebuilder->save_file();
		}
	}

	[[nodiscard]] std::string Receiver::get_filename() const
	{
		return m_filename;
	}

	[[nodiscard]] bool Receiver::check_magic(const std::span<const std::byte> s)
	{
		return s.size() >= 4 && std::equal(s.begin(), s.begin() + 4, magic_number.begin());
	}

	[[noreturn]] void Receiver::handle_error_state() const
	{
		std::cerr << m_error_msg;
		std::cout << "File receive ERR\n";
		exit(EXIT_FAILURE);
	}

	void Receiver::handle_init(const std::span<const std::byte> s)
	{
		LOG_INFO("handling init packet");

		if (m_state != State::WAIT_INIT) {
			m_error_msg = "Received unexpected init message\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		if (s.size() < 15) {
			m_error_msg = "Received init message that is  too short (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		m_expected_chunks = read_uint32(s.subspan(5, 4));
		LOG_DEBUG(simple_format("m_expected_chunks: ", m_expected_chunks));

		if (m_expected_chunks == 0) {
			m_error_msg = "Received init message with chunk count 0 (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		m_total_size = read_uint32(s.subspan(9, 4));
		LOG_DEBUG(simple_format("m_total_size: ", m_total_size));

		const std::uint16_t fname_len{ read_uint16(s.subspan(13, 2)) };
		LOG_DEBUG(simple_format("fname_len: ", fname_len));

		if (static_cast<std::uint16_t>(s.size()) < 15 + fname_len) {
			m_error_msg = "Received init message with missing filename (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		const std::string filename(reinterpret_cast<const char *>(s.subspan(15, fname_len).data()), fname_len);

		m_rebuilder = std::make_unique<FileRebuilder>(filename);
		m_filename = filename;
		m_chunk_map.clear();

		std::cout << "INIT received: file=" << filename << " chunks=" << m_expected_chunks << " size=" << m_total_size << "\n";

		m_state = State::RECEIVING;
	}

	void Receiver::handle_data(const std::span<const std::byte> s)
	{
		LOG_INFO("handling data packet");

		if (m_state != State::RECEIVING) {
			std::cerr << "Received DATA message before INIT, ignoring...\n";
			return;
		}
		if (s.size() < 9) {
			std::cerr << "Received DATA message that is too small, ignoring...\n";
			return;
		}

		const std::uint32_t raw_chunk_id{ read_uint32(s.subspan(5, 4)) };
		if (raw_chunk_id == 0) {
			std::cerr << "Received chunk with id 0 (invalid id)\n";
			exit(EXIT_FAILURE);
		}

		// chunks are indexed from 1 on the network, so here we subtract one
		const std::uint32_t chunk_id{ raw_chunk_id - 1 };

		if (m_expected_chunks != 0 && chunk_id >= m_expected_chunks) {
			std::cerr << "Received chunk id " << raw_chunk_id << " (index " << chunk_id << ") - outside expected range 1.." << m_expected_chunks << "\n";
			exit(EXIT_FAILURE);
		}

		std::vector payload(s.begin() + 9, s.end());

		const auto res{ m_chunk_map.try_emplace(chunk_id, std::move(payload)) };
		if (!res.second) {
			std::cout << "Duplicated chunk id: " << raw_chunk_id << " ignored\n";
		}
	}

	void Receiver::handle_final(const std::span<const std::byte> s)
	{
		LOG_INFO("handling final packet");

		if (m_state != State::RECEIVING) {
			std::cerr << "Received FINAL message before INIT, ignoring...\n";
			return;
		}
		if (s.size() < 37) {
			std::cerr << "Received FINAL message that is too small, ignoring...\n";
			return;
		}

		m_expected_sha.assign(s.begin() + 5, s.begin() + 37);

		// rebuild file from ordered chunks
		std::vector<std::byte> reconstructed{};
		reconstructed.reserve(m_total_size);

		LOG_DEBUG(simple_format("m_chunk_map.size() (chunk received amount): ", m_chunk_map.size()));

		for (std::uint32_t i{ 0 }; i < m_expected_chunks; ++i) {
			const auto it{ m_chunk_map.find(i) };
			if (it == m_chunk_map.end()) {
				m_error_msg = std::string("Missing file chunk: ") + std::to_string(i) + '\n';
				m_state = State::ERROR;
				this->handle_error_state();
			}
			else {
				reconstructed.insert(reconstructed.end(), it->second.begin(), it->second.end());
			}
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

		if (std::ranges::equal(m_expected_sha, hash)) {
			m_rebuilder->add_bytes(reconstructed);
			std::cout << "File received OK\n";
			m_state = State::COMPLETED;
		}
		else {
			m_error_msg = "SHA256 Hash mismatch\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}
	}

} // namespace ServerSide
