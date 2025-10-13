/*
 * VUT FIT (2025/2026) October
 * Author: Petr Hron (xhronpe00)
 * File: encryption.hh
 * Desc: Encryption/decryption functions header
*/

#ifndef ENCRYPTION_H_
#define ENCRYPTION_H_

#include <string>
#include <vector>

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

const std::vector<std::byte> AES_KEY = {
	std::byte{ 0x93 }, std::byte{ 0x54 }, std::byte{ 0x50 }, std::byte{ 0xed },
	std::byte{ 0xc1 }, std::byte{ 0x0d }, std::byte{ 0x90 }, std::byte{ 0x8c },
	std::byte{ 0x59 }, std::byte{ 0xeb }, std::byte{ 0xef }, std::byte{ 0xcf },
	std::byte{ 0x7a }, std::byte{ 0x02 }, std::byte{ 0xd6 }, std::byte{ 0xdd },
	std::byte{ 0x00 }, std::byte{ 0x11 }, std::byte{ 0x22 }, std::byte{ 0x33 },
	std::byte{ 0x44 }, std::byte{ 0x55 }, std::byte{ 0x66 }, std::byte{ 0x77 },
	std::byte{ 0x88 }, std::byte{ 0x99 }, std::byte{ 0xaa }, std::byte{ 0xbb },
	std::byte{ 0xcc }, std::byte{ 0xdd }, std::byte{ 0xee }, std::byte{ 0xff }
};

const std::vector<std::byte> INIT_VECTOR = {
	std::byte{ 0x93 }, std::byte{ 0x54 }, std::byte{ 0x50 }, std::byte{ 0xed },
	std::byte{ 0xc1 }, std::byte{ 0x0d }, std::byte{ 0x90 }, std::byte{ 0x8c },
	std::byte{ 0x59 }, std::byte{ 0xeb }, std::byte{ 0xef }, std::byte{ 0xcf },
	std::byte{ 0x7a }, std::byte{ 0x02 }, std::byte{ 0xd6 }, std::byte{ 0xdd }
};

// first 16 bytes of the AES key as IV (for deterministic output)
//const std::vector INIT_VECTOR{ AES_KEY.begin(), AES_KEY.begin() + BLOCK_SIZE };

[[nodiscard]] std::vector<std::byte> aes_encrypt(const std::vector<std::byte> &bytes);
[[nodiscard]] std::vector<std::byte> aes_decrypt(const std::vector<std::byte> &bytes);

#endif
