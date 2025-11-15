/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: packet_receiver.hh
 * Desc: Server side logic for receiving ICMP data packets
*/

#ifndef PACKET_RECEIVER_H_
#define PACKET_RECEIVER_H_

#include <vector>
#include <span>
#include <map>
#include <cstdint>
#include <memory>

#include "file_rebuilder.hh"

namespace ServerSide
{
	enum class State : std::uint8_t
	{
		WAIT_INIT,
		RECEIVING,
		COMPLETED,
		ERROR
	};

	class Receiver
	{
	public:
		void process_packet(const std::span<const std::byte> packet);
		[[nodiscard]] bool is_complete() const;
		[[nodiscard]] std::string get_filename() const;
		[[nodiscard]] std::uint32_t get_expected_chunks() const;
		void save_file() const;

	private:
		enum State m_state{ State::WAIT_INIT };
		std::unique_ptr<FileRebuilder> m_rebuilder{};
		std::uint32_t m_expected_chunks{};
		std::uint32_t m_expected_total_size{};
		std::map<std::uint32_t, std::vector<std::byte>> m_chunk_map{};
		std::vector<std::byte> m_expected_sha{};
		std::string m_filename{};
		std::string m_error_msg{};

		[[nodiscard]] static bool check_magic(const std::span<const std::byte> s);
		[[noreturn]] void handle_error_state() const;
		void handle_init(const std::span<const std::byte> init_message);
		void handle_data(const std::span<const std::byte> data_message);
		void handle_final(const std::span<const std::byte> final_message);

	}; // class Receiver

} // namespace ServerSide

#endif
