/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: icmp_ftp.hh
 * Desc: Custom protocol header for transferring files over ICMP echo pings
*/

#ifndef ICMP_FTP_H_
#define ICMP_FTP_H_

#include <array>
#include <vector>
#include <map>
#include <span>
#include <cstdint>

#include "file_rebuilder.hh"
#include "logger.hh"

// 0x15 0xA9 0x02 0x37 == 15A 902 37 => (ISA PROJEkT) ;)
constexpr std::array<std::byte, 4> magic_number{
	std::byte{ 0x15 }, std::byte{ 0xA9 }, std::byte{ 0x02 }, std::byte{ 0x37 }
};

namespace ClientSide
{
	enum class MessageType : std::uint8_t { INIT = 0, DATA = 1, FINAL = 2 };

	[[nodiscard]] std::vector<std::byte> build_init_message(const std::uint32_t total_chunks, const std::uint32_t total_size, const std::uint16_t filename_length, const std::string &filename);
	[[nodiscard]] std::vector<std::byte> build_data_message(const std::uint32_t chunk_id, const std::vector<std::byte> &file_data);
	[[nodiscard]] std::vector<std::byte> build_final_message(const std::vector<std::byte> &sha_hash);

} // namespace ClientSide

#endif
