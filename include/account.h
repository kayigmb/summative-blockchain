#ifndef ACCOUNT_H
#define ACCOUNT_H

#include "transaction.h"
#include <openssl/evp.h>

#define MAX_ACCOUNTS 128

typedef enum {
  MEMBER,
  PROVIDER,
  INSURANCE_POOL,
  REINSURANCE_POOL,
  MINER
} AccountType;

typedef struct {
  char address[ADDR_LEN]; /* hex public key = wallet address */
  char label[64];         /* member/provider id or pool name */
  double balance;
  unsigned long nonce;
  AccountType type;
  EVP_PKEY *key; /* private+public key, valid for this session only */
} Account;

typedef struct {
  char name[32];
  char symbol[8];
  double total_supply;
} Token;

extern Account accounts[MAX_ACCOUNTS];
extern int account_count;
extern Token aht;

extern char insurance_addr[ADDR_LEN];
extern char reinsurance_addr[ADDR_LEN];
extern char miner_addr[ADDR_LEN];

void init_accounts(void);
Account *create_account(const char *label, AccountType type, double balance);
Account *get_account(const char *addr);
Account *get_account_by_label(const char *label);
const char *acct_type_name(AccountType t);
double get_balance(const char *addr);
int credit(const char *addr, double amt);
int debit(const char *addr, double amt);

#endif
