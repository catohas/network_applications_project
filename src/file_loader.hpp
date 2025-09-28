/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: file_loader.hpp
 * Desc: Header file for chunk by chunk file loader
*/

#pragma once

#include <fstream>
#include <vector>

class FileLoader
{
public:
    explicit FileLoader(const std::string& filename);
    std::vector<std::byte> get_chunk(const std::size_t size);
    std::uintmax_t get_file_size() const noexcept;
    std::vector<std::byte> get_file_bytes() const noexcept;
    ~FileLoader();
private:
    std::ifstream m_filestream{};
    std::uintmax_t m_filesize{};
    std::vector<std::byte> m_data{};
};
