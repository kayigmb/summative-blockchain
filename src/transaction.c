#include "transaction.h"
#include "crypto.h"
#include <stdio.h>
#include <string.h>

static unsigned long tx_seq = 0;

const char *tx_type_name(TransactionType t) {
  static const char *names[] = {
      "POLICY_ENROLLMENT",    "PREMIUM_PAYMENT",  "REINSURANCE_CONTRIBUTION",
      "CLAIM_SUBMISSION",     "CLAIM_APPROVAL",   "CLAIM_REJECTION",
      "CLAIM_SETTLEMENT",     "TOKEN_TRANSFER",   "SERVICE_REQUEST",
      "PREAUTH_REQUEST",      "PREAUTH_APPROVE",  "MINING_REWARD",
      "POOL_PAYOUT"};
  if (t < 0 || t > TX_POOL_PAYOUT)
    return "UNKNOWN";
  return names[t];
}

const char *new_txid(void) {
  static char buf[64];
  snprintf(buf, sizeof(buf), "TX-%lu", ++tx_seq);
  return buf;
}

/* Canonical string of the signed fields (never includes the signature). */
void tx_serialize(const Transaction *tx, char *out, int cap) {
  snprintf(out, cap, "%s|%s|%s|%.6f|%d|%ld|%lu", tx->id, tx->sender,
           tx->receiver, tx->amount, (int)tx->type, (long)tx->timestamp,
           tx->sender_nonce);
}

void tx_leaf_hash(const Transaction *tx, char out[65]) {
  char buf[1024];
  tx_serialize(tx, buf, sizeof(buf));
  sha256(buf, out);
}

void tx_build(Transaction *tx, const char *sender, const char *receiver,
              double amount, TransactionType type, unsigned long sender_nonce) {
  memset(tx, 0, sizeof(Transaction));
  strncpy(tx->id, new_txid(), sizeof(tx->id) - 1);
  strncpy(tx->sender, sender, ADDR_LEN - 1);
  strncpy(tx->receiver, receiver, ADDR_LEN - 1);
  tx->amount = amount;
  tx->type = type;
  tx->timestamp = time(NULL);
  tx->sender_nonce = sender_nonce;
  tx->sig_len = 0;
}

int tx_sign(Transaction *tx, void *key) {
  char buf[1024];
  tx_serialize(tx, buf, sizeof(buf));
  return sign_msg((EVP_PKEY *)key, buf, tx->signature, &tx->sig_len);
}

/* System transactions (block rewards) carry no signature. */
static int is_system_tx(const Transaction *tx) {
  return tx->type == TX_MINING_REWARD || tx->type == TX_POOL_PAYOUT;
}

/* Verify the ECDSA signature against the sender address (public key). */
int validate_transaction(const Transaction *tx) {
  char buf[1024];
  if (is_system_tx(tx))
    return 1;
  if (tx->sig_len == 0)
    return 0;
  tx_serialize(tx, buf, sizeof(buf));
  return verify_msg(tx->sender, buf, tx->signature, tx->sig_len);
}

void print_transaction(const Transaction *tx) {
  printf("  %-8s  %-22s  amount=%-10.2f  nonce=%-3lu  sig=%u bytes\n", tx->id,
         tx_type_name(tx->type), tx->amount, tx->sender_nonce, tx->sig_len);
}
