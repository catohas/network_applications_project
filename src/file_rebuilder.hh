/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: file_rebuilder.hh
 * Desc: Header for class that rebuilds files byte vectors
*/

#ifndef FILE_REBUILDER_H_
#define FILE_REBUILDER_H_

#include <string>
#include <vector>

class FileRebuilder
{
public:
	explicit FileRebuilder(const std::string_view filename);
	void add_bytes(const std::vector<std::byte> &bytes);
	void save_file() const;

private:
	std::string m_filename{};
	std::vector<std::byte> m_file_bytes{};
};

#endif
