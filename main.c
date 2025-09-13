
#include "bch_codec/bch_codec.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <unistd.h>

#define FAIL(msg)                                                              \
  do {                                                                         \
    perror(msg);                                                               \
    exit(1);                                                                   \
  } while (0)

#define WORD_LEN 63
#define CODEWORD_LEN 255
#define WORD_LEN_BYTES ((WORD_LEN + 7) / 8)
#define CODEWORD_LEN_BYTES ((CODEWORD_LEN + 7) / 8)

void print_word_binary(const uint8_t *word, const ssize_t size) {
  for (ssize_t idx = 0; idx < size; idx++) {
    for (int bit = 7; bit >= 0; bit--) {
      putchar((word[idx] & (1 << bit)) ? '1' : '0');
    }
    putchar(' ');
  }
  putchar('\n');
}

int main(void) {
  struct bch_control *bch_enc = init_bch(8, 30, 0);
  struct bch_control *bch_dec = init_bch(8, 30, 0);
  if (!bch_enc || !bch_dec)
    FAIL("init_bch");

  /* === Defining the keys (w and w_p) === */
  // we choose a random w
  uint8_t w[CODEWORD_LEN_BYTES];
  uint8_t w_p[CODEWORD_LEN_BYTES];
  if (getrandom(w, sizeof(w), 0) != (ssize_t)sizeof(w))
    FAIL("getrandom(w)");
  // and mask out the last bit as it's supposedly 255 bits
  w[CODEWORD_LEN_BYTES - 1] &=
      0xFE; /* keep only 255 bits (clear LSB of last byte) */
  // and now we copy it into w_p
  memcpy(w_p, w, sizeof(w_p));

  for (ssize_t idx = 0; idx < 10; idx++) {
    uint32_t curr;
    getrandom(&curr, sizeof(curr), 0);
    curr %= 255;
    w_p[curr / 8] ^= (uint8_t)(1u << (curr % 8));
  }
  // ssize_t errs[1] = {248};
  // for (ssize_t idx = 0; idx < sizeof(errs) / sizeof(*errs); idx++) {
  //   w_p[errs[idx] / 8] ^= 1 << (errs[idx] % 8);
  // }

  /* === Generating the helper === */
  // sampling the random x (the WORD_LEN-bit secret x)
  uint8_t data[WORD_LEN_BYTES];
  if (getrandom(data, sizeof(data), 0) != (ssize_t)sizeof(data))
    FAIL("getrandom(data)");
  data[WORD_LEN_BYTES - 1] &= 0xFE;

  // getting the ecc bytes
  uint8_t ecc[bch_enc->ecc_bytes];
  memset(ecc, 0, bch_enc->ecc_bytes);
  encode_bch(bch_enc, data, WORD_LEN_BYTES, ecc);

  uint8_t cw[CODEWORD_LEN_BYTES];
  memset(cw, 0, sizeof(cw));
  memcpy(cw, data, WORD_LEN_BYTES);
  memcpy(cw + WORD_LEN_BYTES, ecc, bch_enc->ecc_bytes);

  /* helper = cw XOR w  (bytewise) */
  uint8_t helper[CODEWORD_LEN_BYTES];
  for (size_t i = 0; i < CODEWORD_LEN_BYTES; ++i)
    helper[i] = cw[i] ^ w[i];

  /* === recovery process ===
   * use w_p to xor back helper and attempt to decode
   * recv = helper XOR w_p  -> should equal cw XOR (w XOR w_p)
   */
  uint8_t recv[CODEWORD_LEN_BYTES];
  for (size_t i = 0; i < CODEWORD_LEN_BYTES; ++i)
    recv[i] = helper[i] ^ w_p[i];

  // split recv into recv_data and recv_ecc (byte ranges)
  uint8_t recv_data[WORD_LEN_BYTES];
  uint8_t recv_ecc[bch_dec->ecc_bytes];
  memcpy(recv_data, recv, WORD_LEN_BYTES);
  memcpy(recv_ecc, recv + WORD_LEN_BYTES, bch_dec->ecc_bytes);

  // then we can compute calc_ecc using the recovered data
  uint8_t calc_ecc[bch_dec->ecc_bytes];
  memset(calc_ecc, 0, bch_dec->ecc_bytes);
  encode_bch(bch_dec, recv_data, WORD_LEN_BYTES, calc_ecc);

  /*
   * decode: compare recv_ecc vs calc_ecc. decode_bch() returns error
   * positions (errlocs[]) as bit offsets in the full codeword (0..254).
   */
  unsigned int errlocs[bch_dec->t + 1];
  int errlocs_nb = decode_bch(bch_dec, NULL, WORD_LEN_BYTES, recv_ecc, calc_ecc,
                              NULL, errlocs);

  print_word_binary(w, sizeof(w));
  putchar('\n');
  print_word_binary(w_p, sizeof(w_p));
  putchar('\n');

  if (errlocs_nb > 0) {
    printf("%d errors:\n", errlocs_nb);
    for (int i = 0; i < errlocs_nb; ++i) {
      unsigned int err = errlocs[i];
      printf("error at bit %u (byte %u bit %u)\n", err, err / 8, err % 8);
      w_p[err / 8] ^= (uint8_t)(1u << (err % 8));
    }
  } else if (errlocs_nb == 0) {
    printf("no error\n");
  } else {
    printf("unrecoverable error\n");
  }

  putchar('\n');
  print_word_binary(w_p, sizeof(w_p));
  putchar('\n');
  int cmp_res = memcmp(w, w_p, sizeof(w));
  printf("recovered: %s (%d)\n", cmp_res == 0 ? "true" : "false", cmp_res);

  if (cmp_res != 0)
    exit(1);

  free_bch(bch_enc);
  free_bch(bch_dec);
  return 0;
}
