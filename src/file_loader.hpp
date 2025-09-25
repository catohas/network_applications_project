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
    ~FileLoader();
private:
    std::ifstream m_filestream{};
};
