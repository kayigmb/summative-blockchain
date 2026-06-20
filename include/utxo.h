#ifndef UTXO_H
#define UTXO_H

#include "transaction.h"

#define MAX_UTXO 256

typedef struct {
  char id[64];
  char owner[ADDR_LEN];
  double amount;
  int spent;
} UTXO;

extern UTXO utxos[MAX_UTXO];
extern int utxo_count;

int utxo_create(const char *owner, double amt, char out_id[64]);
int utxo_validate(const char *id);
int utxo_spend(const char *id);
int utxo_spend_amount(const char *owner, double amt);
void utxo_view(void);

#endif
