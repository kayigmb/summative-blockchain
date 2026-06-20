#include "blockchain.h"
#include "account.h"
#include "crypto.h"
#include "mempool.h"
#include <stdio.h>
#include <string.h>

#define RETARGET_INTERVAL 10

Blockchain bc;

void compute_merkle_root(const Transaction *txs, int count,
                         char out[HASH_LEN]) {
  if (count <= 0) {
    sha256("EMPTY", out);
    return;
  }

  char level[MAX_TX][HASH_LEN];
  char next[MAX_TX][HASH_LEN];
  int n = count;

  for (int i = 0; i < count; i++)
    tx_leaf_hash(&txs[i], level[i]);

  while (n > 1) {
    int m = 0;
    for (int i = 0; i < n; i += 2) {
      if (i + 1 < n)
        sha256_pair(level[i], level[i + 1], next[m]);
      else
        sha256_pair(level[i], level[i], next[m]); /* duplicate last */
      m++;
    }
    for (int i = 0; i < m; i++)
      strcpy(level[i], next[i]);
    n = m;
  }
  strcpy(out, level[0]);
}

// -------------------------- Block hash ----------------------------
void compute_block_hash(const Block *b, char out[HASH_LEN]) {
  char buf[512];
  snprintf(buf, sizeof(buf), "%d|%ld|%d|%s|%s|%lu|%s|%d", b->block_id,
           (long)b->timestamp, b->tx_count, b->previous_hash, b->merkle_root,
           b->nonce, b->miner_id, b->difficulty);
  sha256(buf, out);
}

static int hash_meets_target(const char *hash, int difficulty) {
  for (int i = 0; i < difficulty; i++)
    if (hash[i] != '0')
      return 0;
  return 1;
}

/* Increment the block nonce until the hash meets the difficulty target. */
void proof_of_work(Block *b) {
  b->nonce = 0;
  while (1) {
    compute_block_hash(b, b->hash);
    if (hash_meets_target(b->hash, b->difficulty))
      break;
    b->nonce++;
  }
}

/* --------------------------- Genesis ------------------------------ */
void init_chain(void) {
  memset(&bc, 0, sizeof(bc));
  bc.length = 0;
  bc.state.difficulty = 2;
  bc.state.last_retarget_block = 0;
  bc.state.block_reward = 50.0;

  Block g;
  memset(&g, 0, sizeof(Block));
  g.block_id = 0;
  g.timestamp = time(NULL);
  g.tx_count = 0;
  strcpy(g.previous_hash, "0");
  strcpy(g.miner_id, "genesis");
  g.difficulty = bc.state.difficulty;
  compute_merkle_root(g.txs, 0, g.merkle_root);
  proof_of_work(&g);

  bc.chain[bc.length++] = g;
}

/* ------------------------ Tx selection ---------------------------- */
/* Pick top-priority PENDING transactions with a valid signature and a
   non-stale nonce. Selected entries are marked CONFIRMED in the mempool. */
static int select_transactions(Block *b, int limit) {
  mempool_sort();
  int n = 0;
  for (int i = 0; i < mempool.count && n < limit; i++) {
    MempoolEntry *e = &mempool.entries[i];
    if (e->status != PENDING)
      continue;
    if (!validate_transaction(&e->tx))
      continue;

    Account *s = get_account(e->tx.sender);
    if (s && e->tx.sender_nonce <= s->nonce)
      continue;

    b->txs[n++] = e->tx;
    e->status = CONFIRMED;
  }
  return n;
}

/* Confirm effects: advance each sender's account nonce. */
static void apply_block(const Block *b) {
  for (int i = 0; i < b->tx_count; i++) {
    Account *s = get_account(b->txs[i].sender);
    if (s && b->txs[i].sender_nonce > s->nonce)
      s->nonce = b->txs[i].sender_nonce; /* replay protection */
  }
}

static void finalize_block(Block *b, const char *miner) {
  Block *prev = &bc.chain[bc.length - 1];
  b->block_id = bc.length;
  b->timestamp = time(NULL);
  if (b->timestamp <= prev->timestamp)
    b->timestamp = prev->timestamp + 1; /* strictly increasing */
  strcpy(b->previous_hash, prev->hash);
  strncpy(b->miner_id, miner, sizeof(b->miner_id) - 1);
  b->difficulty = bc.state.difficulty;
  compute_merkle_root(b->txs, b->tx_count, b->merkle_root);
  proof_of_work(b);

  bc.chain[bc.length++] = *b;
  apply_block(b);
  mempool_remove_confirmed();

  if (bc.length % RETARGET_INTERVAL == 0)
    retarget_difficulty();
}

/* --------------------------- Solo mining -------------------------- */
int mine_solo(void) {
  if (bc.length >= MAX_BLOCKS) {
    printf("mine_solo: chain is full\n");
    return 0;
  }
  Block b;
  memset(&b, 0, sizeof(Block));

  int n = select_transactions(&b, MAX_TX - 1);
  if (n == 0) {
    printf("mine_solo: no eligible transactions in mempool\n");
    return 0;
  }

  Transaction cb;
  tx_build(&cb, "COINBASE", miner_addr, bc.state.block_reward, TX_MINING_REWARD,
           0);
  cb.sig_len = 0;
  b.txs[n++] = cb;
  b.tx_count = n;

  finalize_block(&b, "miner1");
  credit(miner_addr, bc.state.block_reward);
  aht.total_supply += bc.state.block_reward;

  printf("Solo block #%d mined with %d tx, nonce=%lu, reward=%.2f AHT to "
         "miner1\n",
         b.block_id, b.tx_count, b.nonce, bc.state.block_reward);
  return 1;
}

/* --------------------------- Pool mining -------------------------- */
int mine_pool(int *shares, int n_miners) {
  if (bc.length >= MAX_BLOCKS || n_miners <= 0)
    return 0;
  Block b;
  memset(&b, 0, sizeof(Block));

  int total_shares = 0;
  for (int i = 0; i < n_miners; i++)
    total_shares += shares[i];
  if (total_shares <= 0)
    return 0;

  int n = select_transactions(&b, MAX_TX - n_miners - 1);
  if (n < 0)
    n = 0;

  /* Proportional reward distribution recorded as POOL_PAYOUT transactions. */
  double reward = bc.state.block_reward;
  for (int i = 0; i < n_miners && n < MAX_TX; i++) {
    double payout = reward * shares[i] / total_shares;
    Transaction p;
    tx_build(&p, "COINBASE", miner_addr, payout, TX_POOL_PAYOUT, 0);
    p.sig_len = 0;
    b.txs[n++] = p;
    printf("  pool miner %d: %d shares -> %.2f AHT\n", i + 1, shares[i],
           payout);
  }
  b.tx_count = n;

  finalize_block(&b, "pool");
  credit(miner_addr, reward);
  aht.total_supply += reward;

  printf("Pool block #%d mined with %d tx, nonce=%lu, total reward=%.2f AHT\n",
         b.block_id, b.tx_count, b.nonce, reward);
  return 1;
}

/* ----------------------- Difficulty retarget ---------------------- */
void retarget_difficulty(void) {
  if (bc.length < RETARGET_INTERVAL + 1)
    return;
  int start = bc.length - RETARGET_INTERVAL;
  double total = 0;
  for (int i = start; i < bc.length; i++)
    total += difftime(bc.chain[i].timestamp, bc.chain[i - 1].timestamp);
  double avg = total / RETARGET_INTERVAL;

  int old = bc.state.difficulty;
  if (avg < 30)
    bc.state.difficulty++;
  else if (avg > 90 && bc.state.difficulty > 1)
    bc.state.difficulty--;
  bc.state.last_retarget_block = bc.length;

  printf("[RETARGET] block %d: difficulty %d -> %d (avg block time %.1fs)\n",
         bc.length, old, bc.state.difficulty, avg);
}

void difficulty_status(void) {
  printf("\n--- DIFFICULTY STATUS ---\n");
  printf("  height          : %d\n", bc.length);
  printf("  difficulty      : %d\n", bc.state.difficulty);
  printf("  last retarget   : block %d\n", bc.state.last_retarget_block);
  printf("  block reward    : %.2f AHT\n", bc.state.block_reward);
}

/* ------------------------- View / Verify -------------------------- */
void blockchain_view(void) {
  printf("\n==================== BLOCKCHAIN (%d blocks) ===================\n",
         bc.length);
  for (int i = 0; i < bc.length; i++) {
    Block *b = &bc.chain[i];
    printf("\nBlock #%d  (miner: %s, difficulty %d)\n", b->block_id,
           b->miner_id, b->difficulty);
    printf("  prev   : %.20s...\n", b->previous_hash);
    printf("  merkle : %.20s...\n", b->merkle_root);
    printf("  hash   : %.20s...\n", b->hash);
    printf("  nonce  : %lu   tx_count: %d\n", b->nonce, b->tx_count);
    for (int j = 0; j < b->tx_count; j++)
      print_transaction(&b->txs[j]);
  }
  printf("\n=============================================================\n");
}

int blockchain_verify(void) {
  printf("\n--- BLOCKCHAIN VERIFICATION ---\n");
  for (int i = 0; i < bc.length; i++) {
    Block *b = &bc.chain[i];

    char rehash[HASH_LEN];
    compute_block_hash(b, rehash);
    if (strcmp(rehash, b->hash) != 0) {
      printf("  Block %d: FAIL - block hash mismatch (tampered)\n", i);
      return 0;
    }
    if (!hash_meets_target(b->hash, b->difficulty)) {
      printf("  Block %d: FAIL - proof-of-work invalid\n", i);
      return 0;
    }

    char remerkle[HASH_LEN];
    compute_merkle_root(b->txs, b->tx_count, remerkle);
    if (strcmp(remerkle, b->merkle_root) != 0) {
      printf("  Block %d: FAIL - merkle root mismatch (tx tampered)\n", i);
      return 0;
    }
    if (i > 0 && strcmp(b->previous_hash, bc.chain[i - 1].hash) != 0) {
      printf("  Block %d: FAIL - previous_hash linkage broken\n", i);
      return 0;
    }
    for (int j = 0; j < b->tx_count; j++) {
      if (!validate_transaction(&b->txs[j])) {
        printf("  Block %d: FAIL - invalid signature on tx %s\n", i,
               b->txs[j].id);
        return 0;
      }
    }
    printf("  Block %d: OK\n", i);
  }
  printf("Chain is VALID.\n");
  return 1;
}
