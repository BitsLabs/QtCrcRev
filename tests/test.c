#include "../foss/crcany/crcdbl.h"
#include "../foss/crcany/crc.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <memory.h>
int
main()
{
  word_t  crc = 0, crc_hi = 0;
  model_t model;

  memset(&model, 0, sizeof(model));

  model.width     = 32;
  model.poly_hi   = 0;
  model.poly      = 0x4C11DB7;
  model.ref       = 1;
  model.rev       = 1;
  model.init_hi   = 0;
  model.init      = 0xFFFFFFFF;
  model.xorout_hi = 0;
  model.xorout    = 0xFFFFFFFF;

  unsigned char str[] = "123456789";
  process_model(&model);

#if 0
  crc_bitwise_dbl(&model, &crc_hi, &crc, NULL, 0);
  crc_bitwise_dbl(&model, &crc_hi, &crc, (unsigned char const *)str, 9);
  printf("crc = 0x%lx\n", crc);
#else
  crc_table_wordwise(&model);
  crc  = crc_wordwise(&model, 0, NULL, 0);
  crc  = crc_wordwise(&model, crc, str, 3);
  crc &= 0xFFFFFFFF;
  printf("crc = 0x%lx\n", crc);
  crc = crc_wordwise(&model, crc, str + 3, 6);
  printf("crc = 0x%lx\n", crc);

  for (int i = 0; i < 16; i++)
  {
    for (int j = 0; j < 16; j++)
    {
      printf("0x%08jx ", model.table_byte[i * 16 + j]);
    }

    printf("\n");
  }
#endif
}
