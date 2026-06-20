#include "account.h"
#include "blockchain.h"
#include "cli.h"
#include "storage.h"
#include <stdio.h>

int main(void) {
  printf("=== ALU HEALTHCHAIN ===\n");

  // Load previous state if available, otherwise initialize a fresh chain.
  if (chain_load()) {
    printf("Restored previous state. Run blockchain_verify before "
           "operating.\n");
  } else {
    init_accounts();
    init_chain();
    printf("Fresh chain initialized with genesis block.\n");
  }
  run_cli();

  chain_save();
  printf("Goodbye.\n");
  return 0;
}
