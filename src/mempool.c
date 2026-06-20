#include "mempool.h"
#include <stdio.h>
#include <string.h>

Mempool mempool;

int mempool_has_txid(const char *txid) {
  for (int i = 0; i < mempool.count; i++)
    if (strcmp(mempool.entries[i].tx.id, txid) == 0)
      return 1;
  return 0;
}

int mempool_add(Transaction tx, double fee, TxStatus status) {
  if (mempool.count >= MAX_MEMPOOL)
    return 0;
  if (mempool_has_txid(tx.id))
    return 0; /* duplicate transaction id */
  mempool.entries[mempool.count].tx = tx;
  mempool.entries[mempool.count].fee = fee;
  mempool.entries[mempool.count].status = status;
  mempool.count++;
  return 1;
}

/* Order by fee descending, then timestamp ascending. */
void mempool_sort(void) {
  for (int i = 0; i < mempool.count - 1; i++) {
    for (int j = i + 1; j < mempool.count; j++) {
      MempoolEntry *a = &mempool.entries[i];
      MempoolEntry *b = &mempool.entries[j];
      int swap = 0;
      if (b->fee > a->fee)
        swap = 1;
      else if (b->fee == a->fee && b->tx.timestamp < a->tx.timestamp)
        swap = 1;
      if (swap) {
        MempoolEntry tmp = *a;
        *a = *b;
        *b = tmp;
      }
    }
  }
}

static const char *status_name(TxStatus s) {
  switch (s) {
  case PENDING:
    return "PENDING";
  case CONFIRMED:
    return "CONFIRMED";
  case SUSPICIOUS:
    return "SUSPICIOUS";
  }
  return "?";
}

void mempool_view(void) {
  mempool_sort();
  printf("\n--- MEMPOOL (%d) ---  (sorted by fee desc, time asc)\n",
         mempool.count);
  for (int i = 0; i < mempool.count; i++) {
    MempoolEntry *e = &mempool.entries[i];
    printf("  %-8s  %-22s  amount=%-9.2f  fee=%-6.2f  %s\n", e->tx.id,
           tx_type_name(e->tx.type), e->tx.amount, e->fee,
           status_name(e->status));
  }
}

/* Drop everything that has been confirmed into a block. */
void mempool_remove_confirmed(void) {
  int w = 0;
  for (int i = 0; i < mempool.count; i++) {
    if (mempool.entries[i].status != CONFIRMED) {
      mempool.entries[w++] = mempool.entries[i];
    }
  }
  mempool.count = w;
}
