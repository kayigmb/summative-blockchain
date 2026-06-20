#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <time.h>

#define ADDR_LEN 140
#define SIG_MAX 256

typedef enum {
  TX_POLICY_ENROLLMENT,
  TX_PREMIUM_PAYMENT,
  TX_REINSURANCE_CONTRIBUTION,
  TX_CLAIM_SUBMISSION,
  TX_CLAIM_APPROVAL,
  TX_CLAIM_REJECTION,
  TX_CLAIM_SETTLEMENT,
  TX_TOKEN_TRANSFER,
  TX_SERVICE_REQUEST,
  TX_PREAUTH_REQUEST,
  TX_PREAUTH_APPROVE,
  TX_MINING_REWARD,
  TX_POOL_PAYOUT
} TransactionType;

typedef enum { PENDING, CONFIRMED, SUSPICIOUS } TxStatus;

/* A transaction never stores its own hash. */
typedef struct {
  char id[64];
  char sender[ADDR_LEN];
  char receiver[ADDR_LEN];
  double amount;
  TransactionType type;
  time_t timestamp;
  unsigned long sender_nonce;
  unsigned char signature[SIG_MAX];
  unsigned int sig_len;
} Transaction;

const char *tx_type_name(TransactionType t);
void tx_serialize(const Transaction *tx, char *out, int cap);
void tx_leaf_hash(const Transaction *tx, char out[65]);
int validate_transaction(const Transaction *tx);
void print_transaction(const Transaction *tx);
const char *new_txid(void);

/* Build a transaction in-place; sender_nonce is the account's current nonce. */
void tx_build(Transaction *tx, const char *sender, const char *receiver,
              double amount, TransactionType type, unsigned long sender_nonce);
/* Sign the serialized fields with the sender private key (ECDSA). */
int tx_sign(Transaction *tx, void *key);

#endif
