/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: file_loader.cc
 * Desc: Loads a file chunk by chunk to be sent over ICMP echo messages
*/

#include <iostream>
#include <fstream>
#include <utility>

#include "file_loader.hpp"

FileLoader::FileLoader(const std::string& filename)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "failed to open input file: " << filename << '\n';
        exit(EXIT_FAILURE);
    }
    m_filestream = std::move(file);
}

// If there are not enough bytes to satisfy 'size' only those remaining will be returned
// and if there are no more bytes to be chunked an empty vector is returned
std::vector<std::byte> FileLoader::get_chunk(const std::size_t size)
{
    std::vector<std::byte> buffer(size);

    if (!m_filestream.read(reinterpret_cast<char*>(buffer.data()), static_cast<long>(size))) {
        buffer.resize(static_cast<unsigned long>(m_filestream.gcount()));
    }

    return buffer;
}

FileLoader::~FileLoader()
{
    m_filestream.close();
}
