/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: receiver.cc
 * Desc: Server side logic for receiving ICMP data packets
*/

#include <iostream>

#include "network_protocol.hh"
#include "utils.hh"
#include "logger.hh"
#include "receiver.hh"

#include "encryption.hh"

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
			m_error_msg = "Received packet has a bad magic number.\n";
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

	[[nodiscard]] std::uint32_t Receiver::get_expected_chunks() const
	{
		return m_expected_chunks;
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

		m_expected_total_size = read_uint32(s.subspan(9, 4));
		LOG_DEBUG(simple_format("m_expected_total_size: ", m_expected_total_size));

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

		std::cout << "INIT message received: filename=" << filename << " file_chunks=" << m_expected_chunks << " file_size=" << m_expected_total_size << "\n";

		m_state = State::RECEIVING;
	}

	void Receiver::handle_data(const std::span<const std::byte> s)
	{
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

		const auto res{ m_chunk_map.try_emplace(chunk_id, std::move(aes_decrypt(payload))) };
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
		reconstructed.reserve(m_expected_total_size);

		LOG_DEBUG(simple_format("m_chunk_map.size() (chunk received amount): ", m_chunk_map.size()));

		std::cout << "FINAL message received.\n";
		std::cout << "Received " << m_chunk_map.size() << " file chunks.\n";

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
		if (reconstructed.size() > m_expected_total_size) {
			LOG_INFO(simple_format("truncating chunk with length: ", reconstructed.size(), " to: ", m_expected_total_size));
			reconstructed.resize(m_expected_total_size);
		}

		if (std::ranges::equal(m_expected_sha, sha256_bytes(reconstructed))) {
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
