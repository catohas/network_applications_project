/*
 * VUT FIT (2025/2026) October
 * Author: Petr Hron (xhronpe00)
 * File: encryption.hh
 * Desc: Encryption/decryption functions header
*/

#pragma once

#include <string>

static constexpr std::size_t KEY_SIZE{ 32 };
static constexpr std::size_t BLOCK_SIZE{ 16 };

/*
constexpr std::string key_string{ "xhronpe00" };
constexpr std::vector key_byte_array{
	std::byte{'x'},
	std::byte{'h'},
	std::byte{'r'},
	std::byte{'o'},
	std::byte{'n'},
	std::byte{'p'},
	std::byte{'e'},
	std::byte{'0'},
	std::byte{'0'}
};
*/

const std::vector AES_KEY{ "935450edc10d908c59ebefcf7a02d6dd" };
const std::vector INIT_VECTOR{ AES_KEY.begin(), AES_KEY.begin() + (BLOCK_SIZE - 1) }; // first 16 bytes of AES key
