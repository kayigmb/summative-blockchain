#ifndef FRAUD_H
#define FRAUD_H

#include "transaction.h"

/* Returns 1 if the claim should be flagged SUSPICIOUS. */
int fraud_screen_claim(const char *member_id, const char *provider,
                       double amount, const char *txid);

void fraud_review(void);
int approve_suspicious(const char *txid);
int reject_suspicious(const char *txid);

#endif
