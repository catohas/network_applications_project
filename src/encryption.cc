/*
 * VUT FIT (2025/2026) October
 * Author: Petr Hron (xhronpe00)
 * File: encryption.cc
 * Desc: Encryption/decryption functions
*/

#include <vector>
#include <stdexcept>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include "utils.hh"
#include "encryption.hh"

typedef unsigned char byte;
using EVP_CIPHER_CTX_free_ptr = std::unique_ptr<EVP_CIPHER_CTX, decltype(&::EVP_CIPHER_CTX_free)>;

std::vector<std::byte> aes_encrypt(const std::vector<std::byte> &bytes)
{
	EVP_CIPHER_CTX_free_ptr ctx(EVP_CIPHER_CTX_new(), ::EVP_CIPHER_CTX_free);
	int rc{ EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(AES_KEY.data()), reinterpret_cast<const unsigned char *>(INIT_VECTOR.data())) };
	if (rc != 1) {
		throw std::runtime_error("EVP_EncryptInit_ex failed");
	}

	std::vector<std::byte> encrypted_bytes{};

	// Recovered text expands upto BLOCK_SIZE
	encrypted_bytes.resize(bytes.size() + BLOCK_SIZE);
	int out_len1{ static_cast<int>(encrypted_bytes.size()) };

	rc = EVP_EncryptUpdate(ctx.get(), reinterpret_cast<byte *>(&encrypted_bytes[0]), &out_len1, reinterpret_cast<const byte *>(&bytes[0]), static_cast<int>(bytes.size()));
	if (rc != 1) {
		throw std::runtime_error("EVP_EncryptUpdate failed");
	}

	int out_len2{ static_cast<int>(encrypted_bytes.size()) - out_len1 };
	rc = EVP_EncryptFinal_ex(ctx.get(), reinterpret_cast<byte *>(&encrypted_bytes[0]) + out_len1, &out_len2);
	if (rc != 1) {
		throw std::runtime_error("EVP_EncryptFinal_ex failed");
	}

	// Set cipher text size now that we know it
	encrypted_bytes.resize(out_len1 + out_len2);

	return encrypted_bytes;
}

std::vector<std::byte> aes_decrypt(const std::vector<std::byte> &bytes)
{
	EVP_CIPHER_CTX_free_ptr ctx(EVP_CIPHER_CTX_new(), ::EVP_CIPHER_CTX_free);
	int rc{ EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(AES_KEY.data()), reinterpret_cast<const unsigned char *>(INIT_VECTOR.data())) };
	if (rc != 1) {
		throw std::runtime_error("EVP_DecryptInit_ex failed");
	}

	std::vector<std::byte> decrypted_bytes{};

	// Recovered text contracts upto BLOCK_SIZE
	decrypted_bytes.resize(bytes.size());
	int out_len1{ static_cast<int>(decrypted_bytes.size()) };

	rc = EVP_DecryptUpdate(ctx.get(), reinterpret_cast<byte *>(&decrypted_bytes[0]), &out_len1, reinterpret_cast<const byte *>(&bytes[0]), static_cast<int>(bytes.size()));
	if (rc != 1) {
		throw std::runtime_error("EVP_DecryptUpdate failed");
	}

	int out_len2 = static_cast<int>(decrypted_bytes.size()) - out_len1;
	rc = EVP_DecryptFinal_ex(ctx.get(), reinterpret_cast<byte *>(&decrypted_bytes[0]) + out_len1, &out_len2);
	if (rc != 1) {
		throw std::runtime_error("EVP_DecryptFinal_ex failed");
	}

	// Set recovered text size now that we know it
	decrypted_bytes.resize(out_len1 + out_len2);

	return decrypted_bytes;
}
