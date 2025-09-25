/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: file_rebuilder.cc
 * Desc: Class that rebuilds files from ICMP echo messages
*/

#include <iostream>
#include <algorithm>
#include <fstream>
#include <string>
#include <cstring>

#include "file_rebuilder.hpp"

FileRebuilder::FileRebuilder(const std::string& filename) : m_filename{ filename } { }

void FileRebuilder::add_bytes(const std::vector<std::byte>& bytes)
{
    m_file_bytes.insert(m_file_bytes.end(), bytes.begin(), bytes.end());
}

void FileRebuilder::save_file() const
{
    std::ofstream file(m_filename, std::ios::out | std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + m_filename);
    }

    file.write(reinterpret_cast<const std::ostream::char_type *>(m_file_bytes.data()), m_file_bytes.size());
    if (!file) {
        throw std::runtime_error("Failed to write data to file: " + m_filename);
    }
}
