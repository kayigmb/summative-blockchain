#include "storage.h"
#include "account.h"
#include "blockchain.h"
#include "insurance.h"
#include "mempool.h"
#include "utxo.h"
#include <stdio.h>

/*
 * Binary snapshot format (chain.dat), written in this fixed order:
 *   magic(4) | version(int)
 *   Blockchain bc (blocks + ChainState)
 *   Token aht
 *   int account_count | Account[account_count]
 *   int utxo_count    | UTXO[utxo_count]
 *   Mempool mempool
 *   int policy_count  | Policy[policy_count]
 *   int claim_count   | Claim[claim_count]
 */
#define CHAIN_FILE "chain.dat"
#define MAGIC "HCHN"
#define VERSION 1

int chain_file_exists(void) {
  FILE *f = fopen(CHAIN_FILE, "rb");
  if (f) {
    fclose(f);
    return 1;
  }
  return 0;
}

void chain_save(void) {
  FILE *f = fopen(CHAIN_FILE, "wb");
  if (!f) {
    printf("chain_save: cannot open %s\n", CHAIN_FILE);
    return;
  }
  int version = VERSION;
  fwrite(MAGIC, 1, 4, f);
  fwrite(&version, sizeof(int), 1, f);

  fwrite(&bc, sizeof(Blockchain), 1, f);
  fwrite(&aht, sizeof(Token), 1, f);

  fwrite(&account_count, sizeof(int), 1, f);
  fwrite(accounts, sizeof(Account), account_count, f);

  fwrite(&utxo_count, sizeof(int), 1, f);
  fwrite(utxos, sizeof(UTXO), utxo_count, f);

  fwrite(&mempool, sizeof(Mempool), 1, f);

  fwrite(&policy_count, sizeof(int), 1, f);
  fwrite(policies, sizeof(Policy), policy_count, f);

  fwrite(&claim_count, sizeof(int), 1, f);
  fwrite(claims, sizeof(Claim), claim_count, f);

  fclose(f);
  printf("State saved to %s\n", CHAIN_FILE);
}

int chain_load(void) {
  FILE *f = fopen(CHAIN_FILE, "rb");
  if (!f)
    return 0;

  char magic[4];
  int version = 0;
  if (fread(magic, 1, 4, f) != 4 || fread(&version, sizeof(int), 1, f) != 1 ||
      version != VERSION) {
    fclose(f);
    printf("chain_load: incompatible snapshot\n");
    return 0;
  }

  fread(&bc, sizeof(Blockchain), 1, f);
  fread(&aht, sizeof(Token), 1, f);

  fread(&account_count, sizeof(int), 1, f);
  fread(accounts, sizeof(Account), account_count, f);

  fread(&utxo_count, sizeof(int), 1, f);
  fread(utxos, sizeof(UTXO), utxo_count, f);

  fread(&mempool, sizeof(Mempool), 1, f);

  fread(&policy_count, sizeof(int), 1, f);
  fread(policies, sizeof(Policy), policy_count, f);

  fread(&claim_count, sizeof(int), 1, f);
  fread(claims, sizeof(Claim), claim_count, f);

  fclose(f);

  /* Private key pointers do not survive a save; signatures still verify
     against the on-chain public address. */
  for (int i = 0; i < account_count; i++)
    accounts[i].key = NULL;

  /* Re-resolve the well-known pool addresses by label. */
  Account *a;
  if ((a = get_account_by_label("insurance_pool")))
    snprintf(insurance_addr, ADDR_LEN, "%s", a->address);
  if ((a = get_account_by_label("reinsurance_pool")))
    snprintf(reinsurance_addr, ADDR_LEN, "%s", a->address);
  if ((a = get_account_by_label("miner1")))
    snprintf(miner_addr, ADDR_LEN, "%s", a->address);

  printf("State loaded from %s (%d blocks, %d accounts)\n", CHAIN_FILE,
         bc.length, account_count);
  return 1;
}
