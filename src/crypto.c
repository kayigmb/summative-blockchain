#include "crypto.h"
#include "transaction.h"
#include <openssl/core_names.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <string.h>

static void to_hex(const unsigned char *in, size_t len, char *out) {
  for (size_t i = 0; i < len; i++)
    sprintf(out + (i * 2), "%02x", in[i]);
  out[len * 2] = '\0';
}

void sha256(const char *input, char output[HASH_LEN]) {
  unsigned char hash[SHA256_DIGEST_LENGTH];
  SHA256((const unsigned char *)input, strlen(input), hash);
  to_hex(hash, SHA256_DIGEST_LENGTH, output);
}

void sha256_pair(const char *a, const char *b, char output[HASH_LEN]) {
  char buf[2 * HASH_LEN];
  snprintf(buf, sizeof(buf), "%s%s", a, b);
  sha256(buf, output);
}

/* Generate an EC P-256 keypair. */
EVP_PKEY *keygen(void) {
  EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, NULL);
  EVP_PKEY *pkey = NULL;

  if (!ctx)
    return NULL;
  if (EVP_PKEY_keygen_init(ctx) <= 0)
    goto done;
  if (EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx, NID_X9_62_prime256v1) <= 0)
    goto done;
  EVP_PKEY_keygen(ctx, &pkey);
done:
  EVP_PKEY_CTX_free(ctx);
  return pkey;
}

/* Encode the uncompressed public point as hex; this is the wallet address. */
void pubkey_hex(EVP_PKEY *key, char *out, int cap) {
  unsigned char *enc = NULL;
  size_t len;
  out[0] = '\0';
  if (!key)
    return;
  len = EVP_PKEY_get1_encoded_public_key(key, &enc);
  if (enc && len > 0 && (int)(len * 2 + 1) <= cap)
    to_hex(enc, len, out);
  OPENSSL_free(enc);
}

/* Rebuild an EC P-256 public key from its hex address. */
EVP_PKEY *pubkey_from_hex(const char *hex) {
  size_t hlen = strlen(hex);
  if (hlen == 0 || hlen % 2 != 0)
    return NULL;

  unsigned char pub[200];
  size_t plen = hlen / 2;
  if (plen > sizeof(pub))
    return NULL;
  for (size_t i = 0; i < plen; i++) {
    unsigned int byte;
    if (sscanf(hex + i * 2, "%2x", &byte) != 1)
      return NULL;
    pub[i] = (unsigned char)byte;
  }

  EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_from_name(NULL, "EC", NULL);
  if (!ctx)
    return NULL;

  EVP_PKEY *pkey = NULL;
  OSSL_PARAM params[] = {
      OSSL_PARAM_construct_utf8_string(OSSL_PKEY_PARAM_GROUP_NAME,
                                       (char *)"prime256v1", 0),
      OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, pub, plen),
      OSSL_PARAM_construct_end()};

  if (EVP_PKEY_fromdata_init(ctx) != 1 ||
      EVP_PKEY_fromdata(ctx, &pkey, EVP_PKEY_PUBLIC_KEY, params) != 1)
    pkey = NULL;

  EVP_PKEY_CTX_free(ctx);
  return pkey;
}

/* Sign a message string (SHA-256 + ECDSA). */
int sign_msg(EVP_PKEY *key, const char *msg, unsigned char *sig,
             unsigned int *sig_len) {
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  size_t slen = SIG_MAX;
  int ok = 0;
  if (!ctx || !key)
    goto done;
  if (EVP_DigestSignInit(ctx, NULL, EVP_sha256(), NULL, key) == 1 &&
      EVP_DigestSign(ctx, sig, &slen, (const unsigned char *)msg,
                     strlen(msg)) == 1) {
    *sig_len = (unsigned int)slen;
    ok = 1;
  }
done:
  EVP_MD_CTX_free(ctx);
  return ok;
}

/* Verify a signature against a hex public address. */
int verify_msg(const char *hex_pub, const char *msg, const unsigned char *sig,
               unsigned int sig_len) {
  EVP_PKEY *key = pubkey_from_hex(hex_pub);
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  int ok = 0;
  if (!key || !ctx)
    goto done;
  if (EVP_DigestVerifyInit(ctx, NULL, EVP_sha256(), NULL, key) == 1 &&
      EVP_DigestVerify(ctx, sig, sig_len, (const unsigned char *)msg,
                       strlen(msg)) == 1)
    ok = 1;
done:
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(key);
  return ok;
}
