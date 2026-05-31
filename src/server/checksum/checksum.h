#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <openssl/evp.h>

namespace checksum
{

    // ---------------------------------------------------------------------------
    // Base64 encoding (standard alphabet, with padding)
    // ---------------------------------------------------------------------------
    inline std::string base64Encode(const uint8_t *data, size_t len)
    {
        static constexpr char kAlphabet[] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        out.reserve(4 * ((len + 2) / 3));
        for (size_t i = 0; i < len; i += 3)
        {
            uint32_t b = static_cast<uint32_t>(data[i]) << 16;
            if (i + 1 < len)
                b |= static_cast<uint32_t>(data[i + 1]) << 8;
            if (i + 2 < len)
                b |= data[i + 2];
            out += kAlphabet[(b >> 18) & 0x3F];
            out += kAlphabet[(b >> 12) & 0x3F];
            out += (i + 1 < len) ? kAlphabet[(b >> 6) & 0x3F] : '=';
            out += (i + 2 < len) ? kAlphabet[(b) & 0x3F] : '=';
        }
        return out;
    }

    // ---------------------------------------------------------------------------
    // CRC32C (Castagnoli polynomial, same as Go's crc32.Castagnoli)
    // ---------------------------------------------------------------------------
    namespace detail
    {
        inline std::array<uint32_t, 256> makeCrc32cTable()
        {
            constexpr uint32_t kPoly = 0x82F63B78u; // reversed Castagnoli
            std::array<uint32_t, 256> t{};
            for (int i = 0; i < 256; ++i)
            {
                uint32_t crc = static_cast<uint32_t>(i);
                for (int j = 0; j < 8; ++j)
                    crc = (crc & 1u) ? ((crc >> 1) ^ kPoly) : (crc >> 1);
                t[i] = crc;
            }
            return t;
        }
        inline const std::array<uint32_t, 256> &crc32cTable()
        {
            static const auto kTable = makeCrc32cTable();
            return kTable;
        }
    } // namespace detail

    /// Returns raw 4-byte big-endian CRC32C checksum (matches Go's Sum output)
    inline std::array<uint8_t, 4> crc32cRaw(const uint8_t *data, size_t len)
    {
        const auto &table = detail::crc32cTable();
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i)
            crc = (crc >> 8) ^ table[(crc ^ data[i]) & 0xFFu];
        crc ^= 0xFFFFFFFFu;
        // Big-endian byte order
        return {static_cast<uint8_t>((crc >> 24) & 0xFF),
                static_cast<uint8_t>((crc >> 16) & 0xFF),
                static_cast<uint8_t>((crc >> 8) & 0xFF),
                static_cast<uint8_t>(crc & 0xFF)};
    }

    /// Base64-encoded CRC32C checksum (matches Go's EncodedCrc32cChecksum)
    inline std::string encodedCrc32c(const uint8_t *data, size_t len)
    {
        auto bytes = crc32cRaw(data, len);
        return base64Encode(bytes.data(), bytes.size());
    }

    // ---------------------------------------------------------------------------
    // MD5 via OpenSSL EVP
    // ---------------------------------------------------------------------------

    /// Base64-encoded MD5 hash (matches Go's EncodedMd5Hash)
    inline std::string encodedMd5(const uint8_t *data, size_t len)
    {
        unsigned char hash[EVP_MAX_MD_SIZE];
        unsigned int hashLen = 0;

        EVP_MD_CTX *ctx = EVP_MD_CTX_new();
        if (!ctx)
            return {};
        if (EVP_DigestInit_ex(ctx, EVP_md5(), nullptr) &&
            EVP_DigestUpdate(ctx, data, len) &&
            EVP_DigestFinal_ex(ctx, hash, &hashLen))
        {
            // all steps succeeded
        }
        else
        {
            hashLen = 0;
        }
        EVP_MD_CTX_free(ctx);

        return base64Encode(hash, hashLen);
    }

} // namespace checksum
