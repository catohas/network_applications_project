/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: file_loader.hh
 * Desc: Header file for chunk by chunk file loader
*/

#ifndef FILE_LOADER_H_
#define FILE_LOADER_H_

#include <fstream>
#include <vector>

class FileLoader
{
public:
	explicit FileLoader(const std::string &filename);
	[[nodiscard]] std::vector<std::byte> get_chunk(const std::size_t size);
	[[nodiscard]] std::uintmax_t get_file_size() const noexcept;
	[[nodiscard]] std::vector<std::byte> get_file_bytes() const noexcept;
	~FileLoader();

private:
	std::ifstream m_filestream{};
	std::uintmax_t m_filesize{};
	std::vector<std::byte> m_data{};
};

#endif
