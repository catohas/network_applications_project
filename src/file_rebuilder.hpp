/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: file_rebuilder.hpp
 * Desc: Header for class that rebuilds files from ICMP echo messages
*/

#pragma once

#include <string>
#include <vector>

class FileRebuilder
{
public:
    explicit FileRebuilder(const std::string& filename);
    void add_bytes(const std::vector<std::byte>& bytes);
    void save_file() const;
private:
    std::string m_filename{};
    std::vector<std::byte> m_file_bytes{};
};
