/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: file_loader.cc
 * Desc: Loads a file chunk by chunk to be sent over ICMP echo messages
*/

#include <iostream>
#include <fstream>
#include <utility>
#include <filesystem>

#include "file_loader.hpp"
#include "logger.hpp"

FileLoader::FileLoader(const std::string& filename)
{
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "failed to open input file: " << filename << '\n';
        exit(EXIT_FAILURE);
    }
    m_filestream = std::move(file);
    LOG_INFO(simple_format("loaded input file: ", filename));

    try {
        const std::uintmax_t size{ std::filesystem::file_size(filename) };
        m_filesize = size;
        LOG_INFO(simple_format("loaded file size: ", m_filesize));

        m_data.resize(m_filesize);

        m_filestream.seekg(0, std::ios::beg);
        m_filestream.read(reinterpret_cast<char*>(m_data.data()), m_filesize);

        if (m_filestream.gcount() != static_cast<std::streamsize>(m_filesize)) {
            std::cerr << "failed to read entire file into memory: " << filename << '\n';
            exit(EXIT_FAILURE);
        }

        m_filestream.clear();
        m_filestream.seekg(0, std::ios::beg);
    }
    catch (const std::filesystem::filesystem_error& e) {
        std::cerr << "failed to read input file size: " << filename << '\n';
        std::cerr << e.what() << '\n';
        exit(EXIT_FAILURE);
    }
}

// If there are not enough bytes to satisfy 'size' only those remaining will be returned
// and if there are no more bytes to be chunked an empty vector is returned
std::vector<std::byte> FileLoader::get_chunk(const std::size_t size)
{
    std::vector<std::byte> buffer(size);

    if (!m_filestream.read(reinterpret_cast<char*>(buffer.data()), static_cast<long>(size))) {
        buffer.resize(m_filestream.gcount());
    }

    return buffer;
}

std::uintmax_t FileLoader::get_file_size() const noexcept
{
    return m_filesize;
}

std::vector<std::byte> FileLoader::get_file_bytes() const noexcept
{
    return m_data;
}

FileLoader::~FileLoader()
{
    m_filestream.close();
}
