#ifndef CRYPTO_H
#define CRYPTO_H

#include <openssl/evp.h>

#ifndef HASH_LEN
#define HASH_LEN 65
#endif

void sha256(const char *input, char output[HASH_LEN]);
void sha256_pair(const char *a, const char *b, char output[HASH_LEN]);

EVP_PKEY *keygen(void);
void pubkey_hex(EVP_PKEY *key, char *out, int cap);
EVP_PKEY *pubkey_from_hex(const char *hex);

int sign_msg(EVP_PKEY *key, const char *msg, unsigned char *sig,
             unsigned int *sig_len);
int verify_msg(const char *hex_pub, const char *msg, const unsigned char *sig,
               unsigned int sig_len);

#endif
