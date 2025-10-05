/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: network_protocol.hpp
 * Desc: Custom protocol header for transferring files over ICMP echo pings
*/

#pragma once

#include <array>
#include <vector>
#include <map>
#include <span>
#include <cstdint>

#include "file_rebuilder.hh"
#include "logger.hh"

// 0x15 0xA9 0x02 0x37 == 15A 902 37 => (ISA PROJET) ;)
constexpr std::array<std::byte, 4> magic_number{
	std::byte{ 0x15 }, std::byte{ 0xA9 }, std::byte{ 0x02 }, std::byte{ 0x37 }
};

namespace ClientSide
{
	enum class MessageType : std::uint8_t;
	std::vector<std::byte> build_init_message(const std::uint32_t total_chunks, const std::uint32_t total_size, const std::uint16_t filename_length, const std::string &filename);
	std::vector<std::byte> build_data_message(const std::uint32_t chunk_id, const std::vector<std::byte> &file_data);
	std::vector<std::byte> build_final_message(const std::vector<std::byte> &sha_hash);

} // namespace ClientSide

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
		void process_packet(const std::vector<std::byte> &packet);
		[[nodiscard]] bool is_complete() const;
		void save_file() const;
		[[nodiscard]] std::string get_filename() const;

	private:
		enum State m_state{ State::WAIT_INIT };
		std::unique_ptr<FileRebuilder> m_rebuilder{};
		std::uint32_t m_expected_chunks{};
		std::uint32_t m_total_size{};
		std::map<std::uint32_t, std::vector<std::byte>> m_chunk_map{};
		std::vector<std::byte> m_expected_sha{};
		std::string m_filename{};
		std::string m_error_msg{};

		[[nodiscard]] static bool check_magic(const std::span<const std::byte> s);
		[[noreturn]] void handle_error_state() const;
		void handle_init(const std::span<const std::byte> s);
		void handle_data(const std::span<const std::byte> s);
		void handle_final(const std::span<const std::byte> s);


	}; // class Receiver

} // namespace ServerSide
