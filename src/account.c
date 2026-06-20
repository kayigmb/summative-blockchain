#include "account.h"
#include "crypto.h"
#include <stdio.h>
#include <string.h>

Account accounts[MAX_ACCOUNTS];
int account_count = 0;
Token aht;

char insurance_addr[ADDR_LEN];
char reinsurance_addr[ADDR_LEN];
char miner_addr[ADDR_LEN];

const char *acct_type_name(AccountType t) {
  switch (t) {
  case MEMBER:
    return "MEMBER";
  case PROVIDER:
    return "PROVIDER";
  case INSURANCE_POOL:
    return "INSURANCE_POOL";
  case REINSURANCE_POOL:
    return "REINSURANCE_POOL";
  case MINER:
    return "MINER";
  }
  return "UNKNOWN";
}

Account *create_account(const char *label, AccountType type, double balance) {
  if (account_count >= MAX_ACCOUNTS)
    return NULL;
  if (get_account_by_label(label))
    return NULL;

  Account *a = &accounts[account_count];
  memset(a, 0, sizeof(Account));
  a->key = keygen();
  pubkey_hex(a->key, a->address, ADDR_LEN);
  strncpy(a->label, label, sizeof(a->label) - 1);
  a->balance = balance;
  a->nonce = 0;
  a->type = type;
  account_count++;
  return a;
}

Account *get_account(const char *addr) {
  for (int i = 0; i < account_count; i++)
    if (strcmp(accounts[i].address, addr) == 0)
      return &accounts[i];
  return NULL;
}

Account *get_account_by_label(const char *label) {
  for (int i = 0; i < account_count; i++)
    if (strcmp(accounts[i].label, label) == 0)
      return &accounts[i];
  return NULL;
}

double get_balance(const char *addr) {
  Account *a = get_account(addr);
  return a ? a->balance : 0.0;
}

int credit(const char *addr, double amt) {
  Account *a = get_account(addr);
  if (!a || amt < 0)
    return 0;
  a->balance += amt;
  return 1;
}

int debit(const char *addr, double amt) {
  Account *a = get_account(addr);
  if (!a || amt < 0 || a->balance < amt)
    return 0;
  a->balance -= amt;
  return 1;
}

/* Create the AHT token and the mandatory pool/system wallets. */
void init_accounts(void) {
  strcpy(aht.name, "ALU Health Token");
  strcpy(aht.symbol, "AHT");
  aht.total_supply = 0;

  Account *ins = create_account("insurance_pool", INSURANCE_POOL, 1000000.0);
  Account *rei = create_account("reinsurance_pool", REINSURANCE_POOL, 100000.0);
  Account *min = create_account("miner1", MINER, 0.0);

  strcpy(insurance_addr, ins->address);
  strcpy(reinsurance_addr, rei->address);
  strcpy(miner_addr, min->address);

  aht.total_supply = ins->balance + rei->balance + min->balance;
}
