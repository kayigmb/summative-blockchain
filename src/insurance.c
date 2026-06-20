#include "insurance.h"
#include "account.h"
#include "fraud.h"
#include "mempool.h"
#include "utxo.h"
#include <stdio.h>
#include <string.h>

Policy policies[MAX_POLICIES];
int policy_count = 0;
Claim claims[MAX_CLAIMS];
int claim_count = 0;

/* Build + sign a transaction from an account (not yet added to mempool). */
static void make_tx(Account *sender, const char *receiver, double amount,
                    TransactionType type, Transaction *out) {
  tx_build(out, sender->address, receiver, amount, type, sender->nonce + 1);
  if (sender->key)
    tx_sign(out, sender->key);
}

/* Build, sign and add a transaction in one step. */
static int emit_tx(Account *sender, const char *receiver, double amount,
                   TransactionType type, double fee, TxStatus status) {
  Transaction tx;
  make_tx(sender, receiver, amount, type, &tx);
  return mempool_add(tx, fee, status);
}

/* ----------------------------- Policies ----------------------------- */

Policy *find_policy(const char *policy_id) {
  for (int i = 0; i < policy_count; i++)
    if (strcmp(policies[i].policy_id, policy_id) == 0)
      return &policies[i];
  return NULL;
}

int enroll_policy(const char *member_id, const char *policy_id,
                  const char *plan) {
  Account *member = get_account_by_label(member_id);
  if (!member || member->type != MEMBER) {
    printf("enroll_policy: member '%s' not found\n", member_id);
    return 0;
  }
  if (find_policy(policy_id)) {
    printf("enroll_policy: policy '%s' already exists\n", policy_id);
    return 0;
  }
  if (policy_count >= MAX_POLICIES)
    return 0;

  Policy *p = &policies[policy_count++];
  memset(p, 0, sizeof(Policy));
  strncpy(p->policy_id, policy_id, sizeof(p->policy_id) - 1);
  strncpy(p->member_id, member_id, sizeof(p->member_id) - 1);
  strncpy(p->plan, plan, sizeof(p->plan) - 1);
  p->enrollment_date = time(NULL);
  p->expiry_date = p->enrollment_date + YEAR_SECS;
  p->status = POLICY_ACTIVE;

  emit_tx(member, insurance_addr, 0, TX_POLICY_ENROLLMENT, 1.0, PENDING);
  printf("Policy %s enrolled for %s (plan %s), expires in 365 days\n", policy_id,
         member_id, plan);
  return 1;
}

int renew_policy(const char *policy_id) {
  Policy *p = find_policy(policy_id);
  if (!p) {
    printf("renew_policy: policy '%s' not found\n", policy_id);
    return 0;
  }
  p->enrollment_date = time(NULL);
  p->expiry_date = p->enrollment_date + YEAR_SECS;
  p->status = POLICY_RENEWED;

  Account *member = get_account_by_label(p->member_id);
  if (member)
    emit_tx(member, insurance_addr, 0, TX_POLICY_ENROLLMENT, 1.0, PENDING);
  printf("Policy %s renewed, expiry reset to +365 days\n", policy_id);
  return 1;
}

/* Demo helper: backdate a policy so expiry detection can be shown live. */
int expire_policy(const char *policy_id) {
  Policy *p = find_policy(policy_id);
  if (!p) {
    printf("expire_policy: policy '%s' not found\n", policy_id);
    return 0;
  }
  p->expiry_date = time(NULL) - 1;
  p->status = POLICY_EXPIRED;
  printf("Policy %s forced to EXPIRED (demo)\n", policy_id);
  return 1;
}

static const char *policy_status_name(PolicyStatus s) {
  switch (s) {
  case POLICY_ACTIVE:
    return "ACTIVE";
  case POLICY_EXPIRED:
    return "EXPIRED";
  case POLICY_RENEWED:
    return "RENEWED";
  }
  return "?";
}

/* Update status if past expiry, then return current status. */
static PolicyStatus refresh_policy(Policy *p) {
  if (p->status != POLICY_EXPIRED && time(NULL) > p->expiry_date)
    p->status = POLICY_EXPIRED;
  return p->status;
}

void view_policy(const char *policy_id) {
  Policy *p = find_policy(policy_id);
  if (!p) {
    printf("view_policy: policy '%s' not found\n", policy_id);
    return;
  }
  refresh_policy(p);
  printf("\nPolicy %s\n  member : %s\n  plan   : %s\n  status : %s\n",
         p->policy_id, p->member_id, p->plan, policy_status_name(p->status));
  printf("  expiry : %s", ctime(&p->expiry_date));
}

void policy_status(const char *policy_id) {
  Policy *p = find_policy(policy_id);
  if (!p) {
    printf("policy_status: policy '%s' not found\n", policy_id);
    return;
  }
  refresh_policy(p);
  printf("Policy %s status: %s\n", policy_id, policy_status_name(p->status));
}

/* ----------------------------- Premiums ----------------------------- */

int pay_premium(const char *member_id, double amount) {
  Account *member = get_account_by_label(member_id);
  if (!member || member->type != MEMBER) {
    printf("pay_premium: member '%s' not found\n", member_id);
    return 0;
  }
  if (amount <= 0 || member->balance < amount) {
    printf("pay_premium: invalid amount or insufficient balance\n");
    return 0;
  }

  /* Premium: member -> insurance pool. */
  debit(member->address, amount);
  credit(insurance_addr, amount);
  emit_tx(member, insurance_addr, amount, TX_PREMIUM_PAYMENT, 3.0, PENDING);

  /* Premium creates an unspent output owned by the insurance pool. */
  utxo_create(insurance_addr, amount, NULL);

  /* Automatic 5% reinsurance contribution: insurance pool -> reinsurance. */
  double contribution = amount * 0.05;
  Account *ins = get_account(insurance_addr);
  debit(insurance_addr, contribution);
  credit(reinsurance_addr, contribution);
  emit_tx(ins, reinsurance_addr, contribution, TX_REINSURANCE_CONTRIBUTION, 2.0,
          PENDING);

  printf("Premium %.2f AHT paid by %s; %.2f AHT (5%%) sent to reinsurance "
         "pool\n",
         amount, member_id, contribution);
  return 1;
}

/* ------------------------------ Claims ------------------------------ */

Claim *find_claim(const char *claim_id) {
  for (int i = 0; i < claim_count; i++)
    if (strcmp(claims[i].claim_id, claim_id) == 0)
      return &claims[i];
  return NULL;
}

int submit_claim(const char *claim_id, const char *policy_id,
                 const char *provider_id, double amount) {
  Policy *p = find_policy(policy_id);
  if (!p) {
    printf("submit_claim: policy '%s' not found\n", policy_id);
    return 0;
  }
  Account *provider = get_account_by_label(provider_id);
  if (!provider || provider->type != PROVIDER) {
    printf("submit_claim: provider '%s' not found\n", provider_id);
    return 0;
  }
  if (amount <= 0) {
    printf("submit_claim: amount must be positive\n");
    return 0;
  }
  if (find_claim(claim_id)) {
    printf("submit_claim: claim '%s' already exists\n", claim_id);
    return 0;
  }

  /* Policy expiry is checked on every claim submission. */
  if (refresh_policy(p) == POLICY_EXPIRED) {
    printf("submit_claim: REJECTED - policy %s is EXPIRED\n", policy_id);
    return 0;
  }

  Claim *c = &claims[claim_count++];
  memset(c, 0, sizeof(Claim));
  strncpy(c->claim_id, claim_id, sizeof(c->claim_id) - 1);
  strncpy(c->policy_id, policy_id, sizeof(c->policy_id) - 1);
  strncpy(c->member_id, p->member_id, sizeof(c->member_id) - 1);
  strncpy(c->provider, provider->address, ADDR_LEN - 1);
  c->amount = amount;
  c->state = CLAIM_OPEN;
  c->timestamp = time(NULL);

  Transaction tx;
  make_tx(provider, insurance_addr, amount, TX_CLAIM_SUBMISSION, &tx);

  int flagged =
      fraud_screen_claim(c->member_id, c->provider, amount, tx.id);
  c->suspicious = flagged;

  mempool_add(tx, 2.0, flagged ? SUSPICIOUS : PENDING);
  printf("Claim %s submitted by %s for %.2f AHT%s\n", claim_id, provider_id,
         amount, flagged ? " [FLAGGED SUSPICIOUS]" : "");
  return 1;
}

int approve_claim(const char *claim_id) {
  Claim *c = find_claim(claim_id);
  if (!c) {
    printf("approve_claim: claim '%s' not found\n", claim_id);
    return 0;
  }
  c->state = CLAIM_APPROVED;
  Account *ins = get_account(insurance_addr);
  emit_tx(ins, c->provider, c->amount, TX_CLAIM_APPROVAL, 1.0, PENDING);
  printf("Claim %s APPROVED\n", claim_id);
  return 1;
}

int reject_claim(const char *claim_id) {
  Claim *c = find_claim(claim_id);
  if (!c) {
    printf("reject_claim: claim '%s' not found\n", claim_id);
    return 0;
  }
  c->state = CLAIM_REJECTED;
  Account *ins = get_account(insurance_addr);
  emit_tx(ins, c->provider, 0, TX_CLAIM_REJECTION, 1.0, PENDING);
  printf("Claim %s REJECTED\n", claim_id);
  return 1;
}

/* Settlement: insurance pays first 1000 AHT, reinsurance covers the rest. */
int settle_claim(const char *claim_id) {
  Claim *c = find_claim(claim_id);
  if (!c) {
    printf("settle_claim: claim '%s' not found\n", claim_id);
    return 0;
  }
  if (c->state != CLAIM_APPROVED) {
    printf("settle_claim: claim %s is not APPROVED\n", claim_id);
    return 0;
  }

  Account *ins = get_account(insurance_addr);
  Account *rei = get_account(reinsurance_addr);

  if (c->amount <= 1000.0) {
    if (ins->balance < c->amount) {
      printf("settle_claim: insurance pool has insufficient funds\n");
      return 0;
    }
    utxo_spend_amount(insurance_addr, c->amount); /* consume an output */
    debit(insurance_addr, c->amount);
    credit(c->provider, c->amount);
    emit_tx(ins, c->provider, c->amount, TX_CLAIM_SETTLEMENT, 2.0, PENDING);
    printf("Claim %s settled: insurance pool paid %.2f AHT\n", claim_id,
           c->amount);
  } else {
    double base = 1000.0;
    double excess = c->amount - base;

    utxo_spend_amount(insurance_addr, base);
    debit(insurance_addr, base);
    credit(c->provider, base);
    emit_tx(ins, c->provider, base, TX_CLAIM_SETTLEMENT, 2.0, PENDING);

    /* Reinsurance pool covers the excess but can never go below zero. */
    double covered = excess;
    int partial = 0;
    if (rei->balance < excess) {
      covered = rei->balance;
      partial = 1;
    }
    if (covered > 0) {
      debit(reinsurance_addr, covered);
      credit(c->provider, covered);
      emit_tx(rei, c->provider, covered, TX_CLAIM_SETTLEMENT, 2.0, PENDING);
    }
    printf("Claim %s settled: insurance paid %.2f, reinsurance paid %.2f%s\n",
           claim_id, base, covered,
           partial ? " [PARTIAL - flagged for manual review]" : "");
  }

  c->state = CLAIM_SETTLED;
  return 1;
}

void reinsurance_balance(void) {
  printf("Reinsurance pool balance: %.2f AHT\n", get_balance(reinsurance_addr));
}
