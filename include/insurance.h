#ifndef INSURANCE_H
#define INSURANCE_H

#include "transaction.h"
#include <time.h>

#define MAX_POLICIES 128
#define MAX_CLAIMS 256
#define YEAR_SECS (365L * 24 * 60 * 60)

typedef enum { POLICY_ACTIVE, POLICY_EXPIRED, POLICY_RENEWED } PolicyStatus;
typedef enum {
  CLAIM_OPEN,
  CLAIM_APPROVED,
  CLAIM_REJECTED,
  CLAIM_SETTLED
} ClaimState;

typedef struct {
  char policy_id[64];
  char member_id[64];
  char plan[64];
  time_t enrollment_date;
  time_t expiry_date;
  PolicyStatus status;
} Policy;

typedef struct {
  char claim_id[64];
  char policy_id[64];
  char member_id[64];
  char provider[ADDR_LEN];
  double amount;
  ClaimState state;
  int suspicious;
  time_t timestamp;
} Claim;

extern Policy policies[MAX_POLICIES];
extern int policy_count;
extern Claim claims[MAX_CLAIMS];
extern int claim_count;

int enroll_policy(const char *member_id, const char *policy_id,
                  const char *plan);
Policy *find_policy(const char *policy_id);
int renew_policy(const char *policy_id);
int expire_policy(const char *policy_id); /* demo helper: force expiry */
void view_policy(const char *policy_id);
void policy_status(const char *policy_id);

int pay_premium(const char *member_id, double amount);
int submit_claim(const char *claim_id, const char *policy_id,
                 const char *provider_id, double amount);
Claim *find_claim(const char *claim_id);
int approve_claim(const char *claim_id);
int reject_claim(const char *claim_id);
int settle_claim(const char *claim_id);
void reinsurance_balance(void);

#endif
