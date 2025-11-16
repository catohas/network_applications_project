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

/**
 * @brief Loads and manages file data for chunked transmission.
 *
 * This class reads a file into memory and provides methods to retrieve
 * it in chunks suitable for ICMP packet payloads.
 */
class FileLoader
{
public:
	/**
	 * @brief Constructs a FileLoader and loads the specified file into memory.
	 * @param filename Path to the file to load (relative or absolute)
	 */
	explicit FileLoader(const std::string &filename);

	/**
	 * @brief Retrieves the next chunk of file data.
	 * @param size Maximum size of chunk to retrieve
	 * @return Vector containing up to 'size' bytes, or fewer if at end of file.
	 *         Returns empty vector when no more data is available.
	 */
	[[nodiscard]] std::vector<std::byte> get_chunk(const std::size_t size);

	/**
	 * @brief Gets the total size of the loaded file.
	 * @return File size in bytes
	 */
	[[nodiscard]] std::uintmax_t get_file_size() const noexcept;

	/**
	 * @brief Gets the complete file data as a byte vector.
	 * @return Vector containing all file bytes
	 */
	[[nodiscard]] std::vector<std::byte> get_file_bytes() const noexcept;

	~FileLoader();

private:
	std::ifstream m_filestream{};
	std::uintmax_t m_filesize{};
	std::vector<std::byte> m_data{};
};

#endif
