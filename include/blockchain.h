#ifndef BLOCKCHAIN_H
#define BLOCKCHAIN_H

#include "transaction.h"
#include <time.h>

#ifndef HASH_LEN
#define HASH_LEN 65
#endif

#define MAX_TX 16
#define MAX_BLOCKS 256

typedef struct {
  int block_id;
  time_t timestamp;
  int tx_count;
  char previous_hash[HASH_LEN];
  char merkle_root[HASH_LEN];
  unsigned long nonce; /* block-level PoW nonce only */
  char miner_id[64];
  int difficulty;
  char hash[HASH_LEN];
  Transaction txs[MAX_TX];
} Block;

typedef struct {
  int difficulty;
  int last_retarget_block;
  double block_reward;
} ChainState;

typedef struct {
  Block chain[MAX_BLOCKS];
  int length;
  ChainState state;
} Blockchain;

extern Blockchain bc;

void init_chain(void);
void compute_merkle_root(const Transaction *txs, int count, char out[HASH_LEN]);
void compute_block_hash(const Block *b, char out[HASH_LEN]);
void proof_of_work(Block *b);
int mine_solo(void);
int mine_pool(int *shares, int n_miners);
void retarget_difficulty(void);
void blockchain_view(void);
int blockchain_verify(void);
void difficulty_status(void);

#endif
