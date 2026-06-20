#ifndef MEMPOOL_H
#define MEMPOOL_H

#include "transaction.h"

#define MAX_MEMPOOL 256

typedef struct {
  Transaction tx;
  double fee;
  TxStatus status;
} MempoolEntry;

typedef struct {
  MempoolEntry entries[MAX_MEMPOOL];
  int count;
} Mempool;

extern Mempool mempool;

int mempool_add(Transaction tx, double fee, TxStatus status);
void mempool_sort(void);
void mempool_view(void);
int mempool_has_txid(const char *txid);
void mempool_remove_confirmed(void);

#endif
