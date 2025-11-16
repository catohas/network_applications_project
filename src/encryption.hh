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

/**
 * @brief Derives a 32-byte AES encryption key from the passphrase using SHA-256.
 * @return 32-byte vector containing the derived key
 */
inline std::vector<std::byte> derive_aes_key()
{
	std::vector<std::byte> hash(SHA256_DIGEST_LENGTH);
	SHA256(reinterpret_cast<const unsigned char *>(KEY_PASSPHRASE.data()),
	       KEY_PASSPHRASE.length(),
	       reinterpret_cast<unsigned char *>(hash.data()));
	return hash;
}

/**
 * @brief Derives a 16-byte initialization vector (IV) from the AES key.
 * @return 16-byte vector containing the IV (first 16 bytes of the key)
 */
inline std::vector<std::byte> derive_iv()
{
	auto key{ derive_aes_key() };
	return std::vector(key.begin(), key.begin() + BLOCK_SIZE);
}

/**
 * @brief Gets the cached AES encryption key (singleton)
 * @return Reference to the static 32-byte AES key
 */
inline const std::vector<std::byte> &get_aes_key()
{
	static const std::vector key{ derive_aes_key() };
	return key;
}

/**
 * @brief Gets the cached initialization vector (singleton)
 * @return Reference to the static 16-byte IV
 */
inline const std::vector<std::byte> &get_iv()
{
	static const std::vector iv{ derive_iv() };
	return iv;
}

/**
 * @brief Encrypts data using AES-256-CBC cipher.
 * @param bytes Input data to encrypt
 * @return Encrypted data vector
 * @throws std::runtime_error if encryption fails
 */
[[nodiscard]] std::vector<std::byte> aes_encrypt(const std::vector<std::byte> &bytes);

/**
 * @brief Decrypts data using AES-256-CBC cipher.
 * @param bytes Encrypted data to decrypt
 * @return Decrypted data vector
 * @throws std::runtime_error if decryption fails
 */
[[nodiscard]] std::vector<std::byte> aes_decrypt(const std::vector<std::byte> &bytes);

#endif
