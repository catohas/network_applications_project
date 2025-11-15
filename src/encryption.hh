/*
 * VUT FIT (2025/2026) Winter semester
 * Author: Petr Hron (xhronpe00)
 * File: encryption.hh
 * Desc: Encryption/decryption functions header
*/

#ifndef ENCRYPTION_H_
#define ENCRYPTION_H_

#include <string>
#include <vector>
#include <openssl/sha.h>
#include <cstring>

static constexpr std::size_t KEY_SIZE{ 32 };
static constexpr std::size_t BLOCK_SIZE{ 16 };

static constexpr std::string_view KEY_PASSPHRASE{ "xhronpe00" };

inline std::vector<std::byte> derive_aes_key()
{
	std::vector<std::byte> hash(SHA256_DIGEST_LENGTH);
	SHA256(reinterpret_cast<const unsigned char *>(KEY_PASSPHRASE.data()),
	       KEY_PASSPHRASE.length(),
	       reinterpret_cast<unsigned char *>(hash.data()));
	return hash;
}

inline std::vector<std::byte> derive_iv()
{
	auto key{ derive_aes_key() };
	return std::vector(key.begin(), key.begin() + BLOCK_SIZE);
}

inline const std::vector<std::byte> &get_aes_key()
{
	static const std::vector key{ derive_aes_key() };
	return key;
}

inline const std::vector<std::byte> &get_iv()
{
	static const std::vector iv{ derive_iv() };
	return iv;
}

[[nodiscard]] std::vector<std::byte> aes_encrypt(const std::vector<std::byte> &bytes);
[[nodiscard]] std::vector<std::byte> aes_decrypt(const std::vector<std::byte> &bytes);

#endif
