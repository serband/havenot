#include "readstat_sas.h"

#if HAVE_SAS7BDAT_CRYPTO
#include <openssl/crypto.h>
#include <openssl/evp.h>

/* File layout and key derivation described in the OpenSAS format notes:
 * https://github.com/serband/opensas/blob/237794b45a237b704202cb69834a5c468c5bf14e/docs/sas7bdat-aes.md
 * Only the cipher context, IV and page number mask survive initialization. */
struct sas7bdat_crypto_s {
    EVP_CIPHER_CTX *cipher;
    unsigned char   iv[16];
    uint32_t        mask;
};

static const unsigned char sas_default_iv[16] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};

void sas7bdat_crypto_free(sas7bdat_crypto_t *crypto) {
    if (crypto) {
        EVP_CIPHER_CTX_free(crypto->cipher);
        OPENSSL_clear_free(crypto, sizeof(*crypto));
    }
}

/* Only support standalone datasets without additional dataset passwords.
 * See the corresponding READ/WRITE/ALTER fields in sas_write_header(). */
static int sas7bdat_has_password(const sas_header_info_t *hinfo) {
    uint64_t bits;
    memcpy(&bits, &hinfo->raw_creation_time, sizeof(bits));
    for (int i=0; i<4; i++) {
        unsigned char byte = bits >> (8*i);
        if (hinfo->password_check[i] != byte)
            return 1;
        for (int j=4; j<=12; j+=4) {
            if (hinfo->password_check[j+i] != (byte ^ "LNoe"[i]))
                return 1;
        }
    }
    return 0;
}

readstat_error_t sas7bdat_crypto_init(sas7bdat_crypto_t **out, const sas_header_info_t *hinfo,
        const char *key, size_t key_len) {
    if (!hinfo->u64 || !hinfo->little_endian || sas7bdat_has_password(hinfo))
        return READSTAT_ERROR_UNSUPPORTED_ENCRYPTION;

    if (!key || !key_len || key_len > 64 || memchr(key, '\0', key_len))
        return READSTAT_ERROR_ENCRYPTION_KEY_REQUIRED;
    size_t i = 0;
    while (i < key_len && key[i] == ' ')
        i++;
    if (i == key_len)
        return READSTAT_ERROR_ENCRYPTION_KEY_REQUIRED;

    double timestamp = hinfo->raw_creation_time;
    if (!isfinite(timestamp) || timestamp < -0x1p63 || timestamp >= 0x1p63 ||
            hinfo->page_size % 16 != 0)
        return READSTAT_ERROR_PARSE;

    readstat_error_t retval = READSTAT_ERROR_DECRYPTION;
    sas7bdat_crypto_t *crypto = OPENSSL_zalloc(sizeof(*crypto));
    if (!crypto || !(crypto->cipher = EVP_CIPHER_CTX_new())) {
        sas7bdat_crypto_free(crypto);
        return READSTAT_ERROR_MALLOC;
    }
    crypto->mask = hinfo->page_number_mask;

    /* Both SAS variants encode the zero-padded key before the file-specific
     * derivation. Only the first 32 bytes of the first PBKDF2 output are used. */
    unsigned char padded[64] = { 0 }, encoded[64 + EVP_MAX_BLOCK_LENGTH];
    unsigned char derived[32];
    int len, final_len;
    memcpy(padded, key, key_len);
    if (!PKCS5_PBKDF2_HMAC((const char *)padded, sizeof(padded), NULL, 0, 1200,
                EVP_sha1(), sizeof(derived), derived) ||
            !EVP_EncryptInit_ex(crypto->cipher, EVP_aes_256_cbc(), NULL, derived, sas_default_iv) ||
            !EVP_CIPHER_CTX_set_padding(crypto->cipher, 0) ||
            !EVP_EncryptUpdate(crypto->cipher, encoded, &len, padded, sizeof(padded)) ||
            !EVP_EncryptFinal_ex(crypto->cipher, encoded + len, &final_len) ||
            len + final_len != sizeof(padded))
        goto cleanup;

    if (memcmp(hinfo->encryption, "AES2    ", 8) == 0) {
        memcpy(crypto->iv, hinfo->aes2_field, 16);
        if (!PKCS5_PBKDF2_HMAC((const char *)encoded, 64, hinfo->aes2_field + 16,
                    16, 10000, EVP_sha256(), sizeof(derived), derived))
            goto cleanup;
    } else {
        /* Legacy AES uses signed whole seconds since 1960 in big-endian order. */
        uint64_t seconds = (uint64_t)(int64_t)floor(timestamp);
        if (machine_is_little_endian())
            seconds = byteswap8(seconds);
        memcpy(crypto->iv, sas_default_iv, 16);
        if (!PKCS5_PBKDF2_HMAC((const char *)encoded, 64, (unsigned char *)&seconds,
                    sizeof(seconds), 1200, EVP_sha1(), sizeof(derived), derived))
            goto cleanup;
    }

    if (!EVP_DecryptInit_ex(crypto->cipher, EVP_aes_256_cbc(), NULL, derived, crypto->iv) ||
            !EVP_CIPHER_CTX_set_padding(crypto->cipher, 0))
        goto cleanup;

    *out = crypto;
    retval = READSTAT_OK;
cleanup:
    OPENSSL_cleanse(padded, sizeof(padded));
    OPENSSL_cleanse(encoded, sizeof(encoded));
    OPENSSL_cleanse(derived, sizeof(derived));
    if (retval != READSTAT_OK)
        sas7bdat_crypto_free(crypto);
    return retval;
}

/* Each page starts a separate CBC message. Check its structure before the
 * parser sees any plaintext. This format does not authenticate its contents. */
readstat_error_t sas7bdat_decrypt_page(sas7bdat_crypto_t *crypto, char *page,
        size_t page_size, uint32_t page_number, int bswap) {
    unsigned char *data = (unsigned char *)page;
    unsigned char final[EVP_MAX_BLOCK_LENGTH];
    int len, final_len;
    if (!EVP_DecryptInit_ex(crypto->cipher, NULL, NULL, NULL, crypto->iv) ||
            !EVP_DecryptUpdate(crypto->cipher, data, &len, data, page_size) ||
            !EVP_DecryptFinal_ex(crypto->cipher, final, &final_len) ||
            len != page_size || final_len != 0)
        return READSTAT_ERROR_DECRYPTION;

    if ((sas_read4(page, bswap) ^ crypto->mask) != page_number)
        return READSTAT_ERROR_DECRYPTION;

    uint16_t type = sas_read2(page + 32, bswap);
    uint16_t blocks = sas_read2(page + 34, bswap);
    uint16_t subheaders = sas_read2(page + 36, bswap);
    if (type != SAS_PAGE_TYPE_META && type != SAS_PAGE_TYPE_MIX && type != SAS_PAGE_TYPE_DATA)
        return READSTAT_ERROR_UNSUPPORTED_ENCRYPTION;
    if (SAS_PAGE_HEADER_SIZE_64BIT + subheaders * SAS_SUBHEADER_POINTER_SIZE_64BIT > page_size ||
            (type == SAS_PAGE_TYPE_DATA && (subheaders || page_number == 1)) ||
            (type == SAS_PAGE_TYPE_MIX && blocks < subheaders))
        return READSTAT_ERROR_DECRYPTION;
    return READSTAT_OK;
}
#endif
