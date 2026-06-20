#include "utxo.h"
#include <stdio.h>
#include <string.h>

UTXO utxos[MAX_UTXO];
int utxo_count = 0;

static unsigned long utxo_seq = 0;

int utxo_create(const char *owner, double amt, char out_id[64]) {
  if (utxo_count >= MAX_UTXO || amt <= 0)
    return 0;
  UTXO *u = &utxos[utxo_count];
  snprintf(u->id, sizeof(u->id), "UTXO-%lu", ++utxo_seq);
  strncpy(u->owner, owner, ADDR_LEN - 1);
  u->owner[ADDR_LEN - 1] = '\0';
  u->amount = amt;
  u->spent = 0;
  if (out_id)
    strcpy(out_id, u->id);
  utxo_count++;
  return 1;
}

/* Valid means it exists and is unspent. */
int utxo_validate(const char *id) {
  for (int i = 0; i < utxo_count; i++)
    if (strcmp(utxos[i].id, id) == 0)
      return !utxos[i].spent;
  return 0;
}

/* Consume an output by id; rejects double-spending. */
int utxo_spend(const char *id) {
  for (int i = 0; i < utxo_count; i++) {
    if (strcmp(utxos[i].id, id) == 0) {
      if (utxos[i].spent)
        return 0; /* double-spend */
      utxos[i].spent = 1;
      return 1;
    }
  }
  return 0;
}

/* Spend the first unspent output of an owner that covers amt. */
int utxo_spend_amount(const char *owner, double amt) {
  for (int i = 0; i < utxo_count; i++) {
    if (!utxos[i].spent && strcmp(utxos[i].owner, owner) == 0 &&
        utxos[i].amount >= amt) {
      utxos[i].spent = 1;
      double remainder = utxos[i].amount - amt;
      if (remainder > 0)
        utxo_create(owner, remainder, NULL); /* new unspent output */
      return 1;
    }
  }
  return 0;
}

void utxo_view(void) {
  printf("\n--- UTXO SET (%d) ---\n", utxo_count);
  for (int i = 0; i < utxo_count; i++)
    printf("  %-10s  owner=%.12s...  amount=%-10.2f  %s\n", utxos[i].id,
           utxos[i].owner, utxos[i].amount,
           utxos[i].spent ? "SPENT" : "UNSPENT");
}
