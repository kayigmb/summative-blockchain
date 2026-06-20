#include "cli.h"
#include "account.h"
#include "blockchain.h"
#include "fraud.h"
#include "insurance.h"
#include "mempool.h"
#include "storage.h"
#include "transaction.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_BUF 256

/* ------------------------- input helpers -------------------------- */

static void get_input(const char *prompt, char *buffer, size_t size) {
  printf("%s", prompt);
  fflush(stdout);
  if (fgets(buffer, size, stdin))
    buffer[strcspn(buffer, "\n")] = '\0';
  else
    buffer[0] = '\0';
}

static int get_int_input(const char *prompt) {
  char buffer[INPUT_BUF];
  int value;
  get_input(prompt, buffer, sizeof(buffer));
  return sscanf(buffer, "%d", &value) == 1 ? value : -1;
}

static double get_double_input(const char *prompt) {
  char buffer[INPUT_BUF];
  double value;
  get_input(prompt, buffer, sizeof(buffer));
  return sscanf(buffer, "%lf", &value) == 1 ? value : -1.0;
}

/* ------------------------- menu handlers -------------------------- */

static void handle_register_member(void) {
  char id[64];
  printf("\n--- REGISTER MEMBER ---\n");
  get_input("Member id: ", id, sizeof(id));
  if (create_account(id, MEMBER, 1000.0))
    printf("Member '%s' registered with 1000 AHT\n", id);
  else
    printf("Registration failed (duplicate or full).\n");
}

static void handle_enroll_policy(void) {
  char member[64], policy[64], plan[64];
  printf("\n--- ENROLL POLICY ---\n");
  get_input("Member id: ", member, sizeof(member));
  get_input("Policy id: ", policy, sizeof(policy));
  get_input("Coverage plan (Basic/Standard/Premium): ", plan, sizeof(plan));
  enroll_policy(member, policy, plan);
}

static void handle_pay_premium(void) {
  char member[64];
  printf("\n--- PAY PREMIUM ---\n");
  get_input("Member id: ", member, sizeof(member));
  double amt = get_double_input("Premium amount (AHT): ");
  pay_premium(member, amt);
}

static void handle_submit_claim(void) {
  char claim[64], policy[64], provider[64];
  printf("\n--- SUBMIT CLAIM ---\n");
  get_input("Claim id: ", claim, sizeof(claim));
  get_input("Policy id: ", policy, sizeof(policy));
  get_input("Provider id: ", provider, sizeof(provider));
  double amt = get_double_input("Claim amount (AHT): ");
  if (!get_account_by_label(provider))
    create_account(provider, PROVIDER,
                   0.0); /* register provider on first use */
  submit_claim(claim, policy, provider, amt);
}

static void handle_fraud_review(void) {
  char tx[64];
  fraud_review();
  printf("\n1) Approve suspicious  2) Reject suspicious  3) Back\n");
  int choice = get_int_input("Choice: ");
  if (choice == 1) {
    get_input("Transaction id: ", tx, sizeof(tx));
    printf(approve_suspicious(tx) ? "approved %s for mining\n"
                                  : "no suspicious tx %s\n",
           tx);
  } else if (choice == 2) {
    get_input("Transaction id: ", tx, sizeof(tx));
    printf(reject_suspicious(tx) ? "rejected %s\n" : "no suspicious tx %s\n",
           tx);
  }
}

static void handle_balances(void) {
  char id[64];
  printf("\n--- BALANCES ---\n");
  reinsurance_balance();
  printf("Insurance pool balance: %.2f AHT\n", get_balance(insurance_addr));
  get_input("Wallet id to check (Enter to skip): ", id, sizeof(id));
  if (strlen(id) > 0) {
    Account *a = get_account_by_label(id);
    if (a)
      printf("%s balance: %.2f AHT  (nonce %lu)\n", a->label, a->balance,
             a->nonce);
    else
      printf("account '%s' not found\n", id);
  }
}

static void handle_renew_policy(void) {
  char policy[64];
  get_input("Policy id: ", policy, sizeof(policy));
  renew_policy(policy);
}

static void handle_policy_status(void) {
  char policy[64];
  get_input("Policy id: ", policy, sizeof(policy));
  policy_status(policy);
}

static void handle_approve_claim(void) {
  char claim[64];
  get_input("Claim id: ", claim, sizeof(claim));
  approve_claim(claim);
}

static void handle_reject_claim(void) {
  char claim[64];
  get_input("Claim id: ", claim, sizeof(claim));
  reject_claim(claim);
}

static void handle_settle_claim(void) {
  char claim[64];
  get_input("Claim id: ", claim, sizeof(claim));
  settle_claim(claim);
}

static void handle_token_transfer(void) {
  char from[64], to[64];
  printf("\n--- TOKEN TRANSFER ---\n");
  get_input("From id: ", from, sizeof(from));
  get_input("To id: ", to, sizeof(to));
  double amt = get_double_input("Amount (AHT): ");
  Account *s = get_account_by_label(from);
  Account *r = get_account_by_label(to);
  if (!s || !r) {
    printf("unknown sender or receiver\n");
    return;
  }
  if (amt <= 0 || s->balance < amt) {
    printf("invalid amount or insufficient balance\n");
    return;
  }
  debit(s->address, amt);
  credit(r->address, amt);
  Transaction tx;
  tx_build(&tx, s->address, r->address, amt, TX_TOKEN_TRANSFER, s->nonce + 1);
  if (s->key)
    tx_sign(&tx, s->key);
  mempool_add(tx, 1.0, PENDING);
  printf("%s -> %s : %.2f AHT queued in mempool (%s)\n", from, to, amt, tx.id);
}

static void handle_mine_pool(void) {
  char buf[INPUT_BUF];
  int shares[8], n = 0;
  printf("\n--- POOL MINING ---\n");
  get_input("Miner hash shares (e.g. 70 30): ", buf, sizeof(buf));
  char *tok = strtok(buf, " \t");
  while (tok && n < 8) {
    shares[n++] = atoi(tok);
    tok = strtok(NULL, " \t");
  }
  if (n == 0) {
    shares[0] = 60;
    shares[1] = 40;
    n = 2;
    printf("(no shares given, using 60/40)\n");
  }
  mine_pool(shares, n);
}

static void handle_expire_policy(void) {
  char policy[64];
  printf("\n--- FORCE POLICY EXPIRY (demo) ---\n");
  get_input("Policy id: ", policy, sizeof(policy));
  expire_policy(policy);
}

/* Demo: alter a confirmed block so verification/tamper detection fails. */
static void handle_tamper_block(void) {
  printf("\n--- TAMPER BLOCK (demo) ---\n");
  int idx = get_int_input("Block index to tamper: ");
  if (idx < 0 || idx >= bc.length) {
    printf("invalid block index\n");
    return;
  }
  if (bc.chain[idx].tx_count == 0) {
    printf("block %d has no transactions to alter\n", idx);
    return;
  }
  bc.chain[idx].txs[0].amount += 1000.0;
  printf("Altered amount of tx %s in block %d. Run option 8 to detect it.\n",
         bc.chain[idx].txs[0].id, idx);
}

/* ------------------------- menu rendering ------------------------- */

static void print_menu(void) {
  printf("\n-- Membership & Wallets --\n");
  printf("  1)  Register New Member\n");
  printf("  16) Transfer AHT Between Wallets\n");
  printf("  10) Check Wallet & Reinsurance Balances\n");

  printf("\n-- Policy --\n");
  printf("  2)  Enroll Insurance Policy\n");
  printf("  11) Renew Policy\n");
  printf("  12) View Policy Status\n");
  printf("  19) Force Expiry (demo expiry/rejection)\n");

  printf("\n-- Insurance & Claims --\n");
  printf("  3)  Pay Premium (Triggers Reinsurance)\n");
  printf("  4)  Submit Healthcare Claim\n");
  printf("  13) Approve Claim\n");
  printf("  14) Reject Claim\n");
  printf("  15) Settle Claim\n");

  printf("\n-- Mining & Ledger --\n");
  printf("  6)  Mine Block (Solo / Proof-of-Work)\n");
  printf("  17) Mine Block (Pool / Proportional Reward)\n");
  printf("  5)  View Pending Transactions (Mempool)\n");
  printf("  7)  View Complete Blockchain\n");
  printf("  18) Difficulty & Retarget Status\n");

  printf("\n-- Audit & Security --\n");
  printf("  8)  Verify Chain Linkage & Signatures\n");
  printf("  9)  Fraud Review Pipeline\n");
  printf("  20) Tamper a Block (demo tamper detection)\n");

  printf("\n  0)  Save State and Exit\n");
  printf("==========================================================\n");
}

void run_cli(void) {
  char pause[INPUT_BUF];
  int running = 1;

  while (running) {
    print_menu();
    int choice = get_int_input("Choose an operation (0-20): ");

    switch (choice) {
    case 0:
      running = 0;
      continue;
    case 1:
      handle_register_member();
      break;
    case 2:
      handle_enroll_policy();
      break;
    case 3:
      handle_pay_premium();
      break;
    case 4:
      handle_submit_claim();
      break;
    case 5:
      mempool_view();
      break;
    case 6:
      mine_solo();
      break;
    case 7:
      blockchain_view();
      break;
    case 8:
      blockchain_verify();
      break;
    case 9:
      handle_fraud_review();
      break;
    case 10:
      handle_balances();
      break;
    case 11:
      handle_renew_policy();
      break;
    case 12:
      handle_policy_status();
      break;
    case 13:
      handle_approve_claim();
      break;
    case 14:
      handle_reject_claim();
      break;
    case 15:
      handle_settle_claim();
      break;
    case 16:
      handle_token_transfer();
      break;
    case 17:
      handle_mine_pool();
      break;
    case 18:
      difficulty_status();
      break;
    case 19:
      handle_expire_policy();
      break;
    case 20:
      handle_tamper_block();
      break;
    default:
      printf("Invalid choice (0-20).\n");
      break;
    }

    if (running)
      get_input("\nPress Enter to continue...", pause, sizeof(pause));
  }
}
