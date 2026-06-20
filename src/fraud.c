#include "fraud.h"
#include "blockchain.h"
#include "insurance.h"
#include "mempool.h"
#include <stdio.h>
#include <string.h>

#define DAY_SECS (24 * 60 * 60)

static int txid_in_chain(const char *txid) {
  for (int i = 0; i < bc.length; i++)
    for (int j = 0; j < bc.chain[i].tx_count; j++)
      if (strcmp(bc.chain[i].txs[j].id, txid) == 0)
        return 1;
  return 0;
}

/* Average historical claim amount for a provider (settled or not). */
static double provider_avg_claim(const char *provider) {
  double sum = 0;
  int n = 0;
  for (int i = 0; i < claim_count; i++) {
    if (strcmp(claims[i].provider, provider) == 0) {
      sum += claims[i].amount;
      n++;
    }
  }
  return n ? sum / n : 0.0;
}

/* Count claims a member submitted within the last 24 hours. */
static int member_claims_24h(const char *member_id) {
  time_t now = time(NULL);
  int n = 0;
  for (int i = 0; i < claim_count; i++)
    if (strcmp(claims[i].member_id, member_id) == 0 &&
        now - claims[i].timestamp <= DAY_SECS)
      n++;
  return n;
}

int fraud_screen_claim(const char *member_id, const char *provider,
                       double amount, const char *txid) {
  if (member_claims_24h(member_id) > 3)
    return 1;

  double avg = provider_avg_claim(provider);
  if (avg > 0 && amount > 2 * avg)
    return 1;

  if (txid_in_chain(txid) || mempool_has_txid(txid))
    return 1;

  return 0;
}

void fraud_review(void) {
  printf("\n--- FRAUD REVIEW (suspicious transactions) ---\n");
  int found = 0;
  for (int i = 0; i < mempool.count; i++) {
    if (mempool.entries[i].status == SUSPICIOUS) {
      print_transaction(&mempool.entries[i].tx);
      found++;
    }
  }
  if (!found)
    printf("  (none)\n");
}

int approve_suspicious(const char *txid) {
  for (int i = 0; i < mempool.count; i++) {
    if (mempool.entries[i].status == SUSPICIOUS &&
        strcmp(mempool.entries[i].tx.id, txid) == 0) {
      mempool.entries[i].status = PENDING;
      return 1;
    }
  }
  return 0;
}

int reject_suspicious(const char *txid) {
  for (int i = 0; i < mempool.count; i++) {
    if (mempool.entries[i].status == SUSPICIOUS &&
        strcmp(mempool.entries[i].tx.id, txid) == 0) {
      for (int j = i; j < mempool.count - 1; j++)
        mempool.entries[j] = mempool.entries[j + 1];
      mempool.count--;
      return 1;
    }
  }
  return 0;
}
