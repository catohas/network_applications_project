/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: packet_receiver.cc
 * Desc: Server side logic for receiving ICMP data packets
*/

#include <iostream>

#include "icmp_ftp.hh"
#include "utils.hh"
#include "logger.hh"
#include "packet_receiver.hh"

#include "encryption.hh"

namespace ServerSide
{
	void Receiver::process_packet(const std::span<const std::byte> packet)
	{
		if (packet.size() < 5) {
			m_error_msg = "Received packet too short\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		if (!this->check_magic(packet)) {

			// here we only error out if we are still waiting for INIT packet becuase of the locking mechanism that happens with the first packet
			// if we are past that point we can just ignore bad packets
			if (m_state == State::WAIT_INIT) {
				m_error_msg = "Received INIT packet has a bad magic number.\n";
				m_state = State::ERROR;
				this->handle_error_state();
			}
			else {
				std::cout << "Received a packet with a bad magic number, ignoring...\n";
				return;
			}
		}

		const auto type{ static_cast<ClientSide::MessageType>(std::to_integer<std::uint8_t>(packet[4])) };

		switch (type) {
			case ClientSide::MessageType::INIT:
				handle_init(packet);
				break;
			case ClientSide::MessageType::DATA:
				handle_data(packet);
				break;
			case ClientSide::MessageType::FINAL:
				handle_final(packet);
				break;
			default:
				m_error_msg = "Received message with unknown type! (malformed packet)\n";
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

	void Receiver::handle_init(const std::span<const std::byte> init_message)
	{
		LOG_INFO("handling init packet");

		if (m_state != State::WAIT_INIT) {
			m_error_msg = "Received unexpected INIT message\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		if (init_message.size() < 15) {
			m_error_msg = "Received INIT message that is too short (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		m_expected_chunks = read_uint32(init_message.subspan(5, 4));
		LOG_DEBUG(simple_format("m_expected_chunks: ", m_expected_chunks));

		if (m_expected_chunks == 0) {
			m_error_msg = "Received INIT message with chunk count 0 (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		m_expected_total_size = read_uint32(init_message.subspan(9, 4));
		LOG_DEBUG(simple_format("m_expected_total_size: ", m_expected_total_size));

		const std::uint16_t fname_len{ read_uint16(init_message.subspan(13, 2)) };
		LOG_DEBUG(simple_format("fname_len: ", fname_len));

		if (static_cast<std::uint16_t>(init_message.size()) < 15 + fname_len) {
			m_error_msg = "Received INIT message with missing filename (malformed init)\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		const std::string filename(reinterpret_cast<const char *>(init_message.subspan(15, fname_len).data()), fname_len);

		m_rebuilder = std::make_unique<FileRebuilder>(filename);
		m_filename = filename;
		m_chunk_map.clear();

		std::cout << "INIT message received: filename=" << filename << " file_chunks=" << m_expected_chunks << " file_size=" << m_expected_total_size << "\n";

		m_state = State::RECEIVING;
	}

	void Receiver::handle_data(const std::span<const std::byte> data_message)
	{
		if (m_state != State::RECEIVING) {
			m_error_msg = "Received DATA message before INIT\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}
		if (data_message.size() < 9) {
			m_error_msg = "Received DATA message that is too small\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		const std::uint32_t raw_chunk_id{ read_uint32(data_message.subspan(5, 4)) };
		if (raw_chunk_id == 0) {
			m_state = State::ERROR;
			m_error_msg = "Received chunk with id 0 (invalid id)\n";
			this->handle_error_state();
		}

		// convert 1-indexed network protocol to 0-indexed program logic
		const std::uint32_t chunk_id{ raw_chunk_id - 1 };

		if (m_expected_chunks != 0 && chunk_id >= m_expected_chunks) {
			std::cerr << "Received chunk id " << raw_chunk_id << " (index " << chunk_id << ") - outside expected range 1.." << m_expected_chunks << "\n";
			m_error_msg = "";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		// encrypted payload starts after MAGIC (4B) + TYPE (1B) + chunk_id (4B)
		const std::vector payload(data_message.begin() + 9, data_message.end());

		// try_emplace returns false on duplicate key, which we can ignore
		const auto res{ m_chunk_map.try_emplace(chunk_id, std::move(aes_decrypt(payload))) };
		if (!res.second) {
			std::cout << "Duplicated chunk id: " << raw_chunk_id << " ignored\n";
		}
	}

	void Receiver::handle_final(const std::span<const std::byte> final_message)
	{
		LOG_INFO("handling final packet");

		if (m_state != State::RECEIVING) {
			m_error_msg = "Received FINAL message before INIT\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}
		if (final_message.size() < 37) {
			m_error_msg = "Received FINAL message that is too small\n";
			m_state = State::ERROR;
			this->handle_error_state();
		}

		// store expected SHA256 (32B) for later comparison
		m_expected_sha.assign(final_message.begin() + 5, final_message.begin() + 37);

		// rebuild file from ordered chunks
		std::vector<std::byte> reconstructed{};
		reconstructed.reserve(m_expected_total_size);

		LOG_DEBUG(simple_format("m_chunk_map.size() (chunk received amount): ", m_chunk_map.size()));

		std::cout << "FINAL message received.\n";
		std::cout << "Received " << m_chunk_map.size() << " file chunks.\n";

		// reconstruct file by iterating chunks in order, detecting missing chunks
		for (std::uint32_t i{ 0 }; i < m_expected_chunks; ++i) {
			const auto it{ m_chunk_map.find(i) };
			if (it == m_chunk_map.end()) {
				m_error_msg = std::string("Missing file chunk: ") + std::to_string(i) + '\n';
				m_state = State::ERROR;
				this->handle_error_state();
			}
			else {
				// append chunk in order, duplicates are ignored earlier
				reconstructed.insert(reconstructed.end(), it->second.begin(), it->second.end());
			}
		}

		// remove padding from last chunk if encryption added extra bytes
		if (reconstructed.size() > m_expected_total_size) {
			LOG_INFO(simple_format("truncating chunk with length: ", reconstructed.size(), " to: ", m_expected_total_size));
			reconstructed.resize(m_expected_total_size);
		}

		// verify integrity before giving data to FileRebuilder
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
