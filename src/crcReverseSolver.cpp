/*
 * =============================================================================
 * NOTICE: THIS SOFTWARE IS CONFIDENTIAL AND PROPRIETARY PROPERTY OF
 * Larixsoft, INC.
 * (c) Copyright 2019 Larixsoft, Inc. All rights reserved.
 *
 * name: crcsolver.cpp
 * date: 2019-06-23
 * =============================================================================
 */


#include <QCoreApplication>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QtEndian>
#include <algorithm>
#include <QSysInfo>
#include <QList>
#include <QPair>
#include "crcgen.h"
#include "crcdbl.h"
#include "crc_utils.h"
#include "constants.h"
#include "logger.h"
#include "common_defs.h"
#include "crcReverseSolver.h"

#define BIT_VAL(val, bit)    (((val) >> (bit)) & (1ul))
#define MAX_CANDIDATES    16


CrcReverseSolver::CrcReverseSolver()
{
}


uint64_t
CrcReverseSolver::reflect(uint64_t crc, uint8_t bitnum)
{
  // reflects the lower 'bitnum' bits of 'crc'

  if (bitnum <= 0)
  {
    return crc;
  }

  if (bitnum > sizeof(uint64_t) * CHAR_BIT)
  {
    bitnum = sizeof(uint64_t) * CHAR_BIT;
  }

  uint64_t res = crc & 0x01;

  for (int i = 0; i < bitnum - 1; i++)
  {
    crc >>= 1;
    res = (res << 1) | (crc & 0x01);
  }

  return res;
} // reflect


#if 0
uint64_t
CrcReverseSolver::MatrixMultiplyVector(uint64_t* m, uint64_t v, uint8_t order)
{
  uint64_t res = 0;

  for (uint8_t row = 0; row < order; row++)
  {
    uint64_t temp = 0;

    for (uint8_t col = 0; col < order; col++)
    {
      temp ^= m[row * order + col] * BIT_VAL(v, col);
    }

    res |= ((uint64_t)(temp % 2) << (row));
  }

  // printf("Vector value is 0x%llX\n", res);
  // uint64_t res2 = reflect(res, order);
  // printf("reflect value is 0x%llX\n", res2);

  return res;
} // MatrixMultiplyVector


uint64_t
CrcReverseSolver::MatrixMultiplyVector2(uint64_t* m, uint64_t v, uint8_t rows, uint8_t cols)
{
  uint64_t res = 0;

  for (int row = 0; row < rows; row++)
  {
    uint64_t temp = 0;

    for (uint8_t col = 0; col < rows; col++)
    {
      temp ^= m[row * cols + col] * BIT_VAL(v, col);
    }

    res |= ((uint64_t)(temp % 2) << row);
  }

  // printf("2 Vector value is 0x%llX\n", res);
  uint64_t res2 = CrcReverseSolver::reflect(res, rows);

  // printf("2 reflect value is 0x%llX\n", res2);

  return res;
} // MatrixMultiplyVector2


#endif

CrcReverseSolver::CrcReverseSolver(uint8_t  order_val,
                                   uint64_t polynom_val,
                                   uint64_t crcinit_val,
                                   uint64_t crcxor_val,
                                   bool     refin_val,
                                   bool     refout_val)
  : order(order_val)
  , polynom(polynom_val)
  , crcinit(crcinit_val)
  , crcxor(crcxor_val)
  , refin(refin_val)
  , refout(refout_val)
  , t1(nullptr)
  , t2(nullptr)
  , free_variables_counter(0)
// at first, compute constant bit masks for whole CrcReverseSolver and CrcReverseSolver high bit
{
  msbmask = (uint64_t)1 << (order - 1);
  crcmask = ((msbmask - 1) << 1) | 1;


  // check parameters

  if ((order < 1) || (order > 64))
  {
    printf("ERROR, invalid order, it must be between 1..32.\n");
    return;
  }

  if (polynom != (polynom & crcmask))
  {
    printf("ERROR, invalid polynom.\n");
    return;
  }

  if (crcinit != (crcinit & crcmask))
  {
    printf("ERROR, invalid crcinit.\n");
    return;
  }

  if (crcxor != (crcxor & crcmask))
  {
    printf("ERROR, invalid crcxor.\n");
    return;
  }

  auto var_size = order * sizeof(uint64_t);

  free_variables = (uint64_t*)::operator new(var_size);
  memset(free_variables, 0, order * sizeof(uint64_t));

  auto mat_size = order * (order + 1) * MAX_CANDIDATES * sizeof(uint64_t);

  candicate_mats = (uint64_t*)::operator new(mat_size);
  memset(candicate_mats, 0, mat_size);
  calculateInit();
  // generate lookup table
  generate_crc_table();
}


CrcReverseSolver::~CrcReverseSolver()
{
  if (free_variables)
  {
    delete free_variables;
    free_variables = nullptr;
  }

  if (candicate_mats)
  {
    delete candicate_mats;
    candicate_mats = nullptr;
  }
}


uint64_t
CrcReverseSolver::swap(uint64_t x)
{
  uint64_t y;
  unsigned n = 7;

  y = x & 0xff;

  while (x >>= 8)
  {
    y <<= 8;
    y |= x & 0xff;
    n--;
  }

  return y << (n << 3);
}


void
CrcReverseSolver::generate_crc_table()
{
  // make CrcReverseSolver lookup table used by table algorithms
  int i, j;
  uint64_t bit, crc;

  for (i = 0; i < 256; i++)
  {
    crc = (uint64_t)i;

    if (refin)
    {
      crc = reflect(crc, 8);
    }

    crc <<= order - 8;

    for (j = 0; j < 8; j++)
    {
      bit = crc & msbmask;
      crc <<= 1;

      if (bit)
      {
        crc ^= polynom;
      }
    }

    if (refin)
    {
      crc = reflect(crc, order);
    }

    crc &= crcmask;
    crctab[i] = crc;
  }
} // CrcReverseSolver::generate_crc_table


uint64_t
CrcReverseSolver::crctablefast(uint8_t* p, uint64_t len)
{
  // fast lookup table algorithm without augmented zero bytes, e.g. used in pkzip.
  // only usable with polynom orders of 8, 16, 24 or 32.

  uint64_t crc = crcinit_direct;

  if (refin)
  {
    crc = reflect(crc, order);
  }

  if (!refin)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (order - 8)) & 0xff) ^ *p++];
    }
  }
  else
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff) ^ *p++];
    }
  }

  if (refout ^ refin)
  {
    crc = reflect(crc, order);
  }

  crc ^= crcxor;
  crc &= crcmask;

  return crc;
} // CrcReverseSolver::crctablefast


uint64_t
CrcReverseSolver::crctable(uint8_t* p, uint64_t len)
{
  // normal lookup table algorithm with augmented zero bytes.
  // only usable with polynom orders of 8, 16, 24 or 32.

  uint64_t crc = crcinit_nondirect;

  if (refin)
  {
    crc = reflect(crc, order);
  }

  if (!refin)
  {
    while (len--)
    {
      crc = ((crc << 8) | *p++) ^ crctab[(crc >> (order - 8)) & 0xff];
    }
  }
  else
  {
    while (len--)
    {
      crc = ((crc >> 8) | (*p++ << (order - 8))) ^ crctab[crc & 0xff];
    }
  }

  if (!refin)
  {
    while (++len < order / 8)
    {
      crc = (crc << 8) ^ crctab[(crc >> (order - 8)) & 0xff];
    }
  }
  else
  {
    while (++len < order / 8)
    {
      crc = (crc >> 8) ^ crctab[crc & 0xff];
    }
  }

  if (refout ^ refin)
  {
    crc = reflect(crc, order);
  }

  crc ^= crcxor;
  crc &= crcmask;

  return crc;
} // CrcReverseSolver::crctable


uint64_t
CrcReverseSolver::crcbitbybit(uint8_t* p, uint64_t len)
{
  // bit by bit algorithm with augmented zero bytes.
  // does not use lookup table, suited for polynom orders between 1...32.

  uint64_t i, j, c, bit;
  uint64_t crc = crcinit_nondirect;

  for (i = 0; i < len; i++)
  {
    c = (uint64_t)*p++;

    if (refin)
    {
      c = reflect(c, 8);
    }

    for (j = 0x80; j; j >>= 1)
    {
      bit = crc & msbmask;
      crc <<= 1;

      if (c & j)
      {
        crc |= 1;
      }

      if (bit)
      {
        crc ^= polynom;
        crc &= crcmask;
      }
    }
  }

  for (i = 0; i < order; i++)
  {
    bit = crc & msbmask;
    crc <<= 1;

    if (bit)
    {
      crc ^= polynom;
      crc &= crcmask;
    }
  }

  if (refout)
  {
    crc = reflect(crc, order);
  }

  crc ^= crcxor;
  crc &= crcmask;

  return crc;
} // CrcReverseSolver::crcbitbybit


void
CrcReverseSolver::calculateTnMatrix3WithInit(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t len, uint64_t init)
{
  // uint64_t reg = crcinit_direct;

  for (uint8_t k = 0; k < order; k++)
  {
    uint64_t reg = (BIT_VAL(init, k) << k);

    // printf("init: k = %d,reg = 0x%llX\n",k,reg);
    for (uint8_t j = 0; j < len; j++)
    {
      uint8_t octet = 0;      // in_data[j];

      if (refin)
      {
        octet = reflect(octet, 8);
      }

      for (int i = 0; i < 8; i++)
      {
        uint64_t topbit = reg & msbmask;

        if (octet & (0x80 >> i))
        {
          topbit ^= msbmask;
        }

        reg <<= 1;

        if (topbit)
        {
          reg ^= polynom;
        }
      }

      reg &= crcmask;
    }

    if (refout)
    {
      reg = reflect(reg, order);
    }

    // printf("final: k = %d,reg = 0x%llX\n",k,reg);
    fillMatrixColumns(mat, rows, cols, k, reg);
    // dumpMatrix(mat,rows,cols);
  }

  // return reg ^ crcxor;
} // CrcReverseSolver::calculateTnMatrix3WithInit


void
CrcReverseSolver::calculateTnMatrix3(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t len)
{
  // uint64_t reg = crcinit_direct;

  for (uint8_t k = 0; k < order; k++)
  {
    uint64_t reg = ((uint64_t)1 << k);

    // printf("init: k = %d,reg = 0x%llX\n",k,reg);
    for (uint8_t j = 0; j < len; j++)
    {
      char octet = 0;      // in_data[j];

      if (refin)
      {
        octet = reflect(octet, 8);
      }

      for (uint8_t i = 0; i < 8; i++)
      {
        uint64_t topbit = reg & msbmask;

        if (octet & (0x80 >> i))
        {
          topbit ^= msbmask;
        }

        reg <<= 1;

        if (topbit)
        {
          reg ^= polynom;
        }
      }

      reg &= crcmask;
    }

    // printf("reg = 0x%llX\n",reg);
    if (0 /*refout*/)
    {
      reg = reflect(reg, order);
      // printf("reflected reg = 0x%llX\n",reg);
    }

    // printf("final: k = %d,reg = 0x%llX\n",k,reg);
    fillMatrixColumns(mat, rows, cols, k, reg);
    // dumpMatrix(mat,rows,cols);
  }

  // dumpMatrix(mat,rows,cols);
} // CrcReverseSolver::calculateTnMatrix3


uint64_t
CrcReverseSolver::calculateTWithInit(uint8_t len, uint64_t init)
{
  uint64_t reg = init;

  for (uint8_t j = 0; j < len; j++)
  {
    char octet = 0;    // in_data[j];

    if (refin)
    {
      octet = reflect(octet, 8);
    }

    for (uint8_t i = 0; i < 8; i++)
    {
      uint64_t topbit = reg & msbmask;

      if (octet & (0x80 >> i))
      {
        topbit ^= msbmask;
      }

      reg <<= 1;

      if (topbit)
      {
        reg ^= polynom;
      }
    }

    reg &= crcmask;
  }

  if (refout)
  {
    reg = reflect(reg, order);
  }

  return reg;
} // CrcReverseSolver::calculateTWithInit


uint64_t
CrcReverseSolver::calculateT3(uint8_t* in_data, uint8_t len)
{
  (void)in_data;

  uint64_t reg = crcinit_direct;

  for (uint8_t j = 0; j < len; j++)
  {
    uint8_t octet = 0;    // in_data[j];

    if (refin)
    {
      octet = reflect(octet, 8);
    }

    for (uint8_t i = 0; i < 8; i++)
    {
      uint64_t topbit = reg & msbmask;

      if (octet & (0x80 >> i))
      {
        topbit ^= msbmask;
      }

      reg <<= 1;

      if (topbit)
      {
        reg ^= polynom;
      }
    }

    reg &= crcmask;
  }

  if (refout)
  {
    reg = reflect(reg, order);
  }

  return reg;
} // CrcReverseSolver::calculateT3


uint64_t
CrcReverseSolver::bit_by_bit_fast(uint8_t* in_data, uint8_t len)
{
  uint64_t reg = crcinit_direct;

  for (int j = 0; j < len; j++)
  {
    uint8_t octet = in_data[j];

    if (refin)
    {
      octet = reflect(octet, 8);
    }

    for (uint8_t i = 0; i < 8; i++)
    {
      uint64_t topbit = reg & msbmask;

      if (octet & (0x80 >> i))
      {
        topbit ^= msbmask;
      }

      reg <<= 1;

      if (topbit)
      {
        reg ^= polynom;
      }
    }

    reg &= crcmask;
  }

  if (refout)
  {
    reg = reflect(reg, order);
  }

  return reg ^ crcxor;
} // CrcReverseSolver::bit_by_bit_fast


uint64_t
CrcReverseSolver::crcbitbybitfast(uint8_t* p, uint64_t len)
{
  // fast bit by bit algorithm without augmented zero bytes.
  // does not use lookup table, suited for polynom orders between 1...32.

  uint64_t i, j, c, bit;
  uint64_t crc = crcinit_direct;

  for (i = 0; i < len; i++)
  {
    c = (uint64_t)*p++;     // asdatseta

    if (refin)              // teatseaet
    {
      c = reflect(c, 8);
    }

    for (j = 0x80; j; j >>= 1)
    {
      bit = crc & msbmask;
      crc <<= 1;

      if (c & j)
      {
        bit ^= msbmask;
      }

      if (bit)
      {
        crc ^= polynom;
      }
    }
  }

  if (refout)
  {
    crc = reflect(crc, order);
  }

  crc ^= crcxor;
  crc &= crcmask;

  return crc;
} /* crcbitbybitfast */


uint64_t
CrcReverseSolver::calculateCrcValue(uint8_t* p, uint64_t len)
{
  return crctablefast((uint8_t*)p, len);
}


void
CrcReverseSolver::calculateInit()
{
  int i;
  uint64_t bit, crc;


  crcinit_direct = crcinit;
  crc = crcinit;

  for (i = 0; i < order; i++)
  {
    bit = crc & 1;

    if (bit)
    {
      crc ^= polynom;
      crc &= crcmask;
    }

    crc >>= 1;

    if (bit)
    {
      crc |= msbmask;
    }
  }

  crcinit_nondirect = crc;
} // CrcReverseSolver::calculateInit


uint64_t
CrcReverseSolver::calculateT2(uint8_t* p, uint64_t len)
{
  (void)p;

  uint64_t crc = crcinit_direct;

  for (uint32_t i = 0; i < len; i++)
  {
    for (uint32_t j = 0x80; j; j >>= 1)
    {
      if (crc & msbmask)
      {
        crc <<= 1;
        crc ^= polynom;
        crc &= crcmask;
      }
      else
      {
        crc <<= 1;
        crc &= crcmask;
      }
    }
  }

  if (refout)
  {
    crc = reflect(crc, order);
  }

  return crc;
} // CrcReverseSolver::calculateT2


uint64_t
CrcReverseSolver::calculateTnI_Value(uint8_t* p, uint64_t len)
{
  (void)p;

  uint64_t crc = crcinit_direct;

  if (refin)
  {
    crc = reflect(crc, order);
  }

#if 1
  if (!refin)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (order - 8)) & 0xff)];
      crc &= crcmask;
    }
  }
  else
#endif
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff)];
      crc &= crcmask;
    }
  }

  return crc;
} // CrcReverseSolver::calculateTnI_Value


void
CrcReverseSolver::calculateTM(uint64_t* mat, uint8_t rows, uint8_t cols, uint64_t len)
{
  uint64_t crc = 0;
  uint64_t final_crc = 0;

  for (uint8_t pos = 0; pos < order; pos++)
  {
    crc = (1 << pos) /*& crcinit_direct*/;

    for (uint32_t i = 0; i < len; i++)
    {
      for (uint32_t j = 0x80; j; j >>= 1)
      {
        if (crc & msbmask)
        {
          crc <<= 1;
          crc ^= polynom;
          crc &= crcmask;
        }
        else
        {
          crc <<= 1;
          crc &= crcmask;
        }
      }
    }

    if (refout)
    {
      crc = reflect(crc, order);
    }

    fillMatrixColumns(mat, rows, cols, pos, crc);
    crc &= crcmask;
    final_crc ^= crc;
  }
} // CrcReverseSolver::calculateTM


void
CrcReverseSolver::calculateTM2(uint64_t* mat, uint8_t rows, uint8_t cols, uint64_t len)
{
  uint64_t crc = 0;
  uint64_t final_crc = 0;

  for (uint8_t pos = 0; pos < order; pos++)
  {
    crc = (1 << pos) /*& crcinit_direct*/;

    for (uint32_t i = 0; i < len; i++)
    {
      for (uint32_t j = 0x80; j; j >>= 1)
      {
        if (crc & msbmask)
        {
          crc <<= 1;
          crc ^= polynom;
          crc &= crcmask;
        }
        else
        {
          crc <<= 1;
          crc &= crcmask;
        }
      }
    }

    if (refout)
    {
      crc = reflect(crc, order);
    }

    fillMatrixColumns(mat, rows, cols, pos, crc);
    crc &= crcmask;
    final_crc ^= crc;
  }
} // CrcReverseSolver::calculateTM2


void
CrcReverseSolver::fillMatrixColumns(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t col, uint64_t val)
{
  for (uint8_t row = 0; row < rows; row++)
  {
    uint64_t pos = row * cols + col;

    mat[pos] = BIT_VAL(val, (rows - 1 - row));
  }
}


void
CrcReverseSolver::dumpMatrix(uint64_t* mat, uint8_t rows, uint8_t cols)
{
  if (mat)
  {
    for (uint8_t r = 0; r < rows; r++)
    {
      for (uint8_t c = 0; c < cols; c++)
      {
        uint64_t pos = r * cols + c;

        printf("%1d ", (int)mat[pos]);
      }

      printf("\n");
    }
  }

  printf("\n");
}


void
CrcReverseSolver::xor_row(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t from, uint8_t to)
{
  (void)rows;

  for (uint8_t k = 0; k < cols; k++)
  {
    uint64_t src = from * cols + k;
    uint64_t dst = to * cols + k;

    mat[dst] ^= mat[src];
  }
}


uint64_t
CrcReverseSolver::array2Hex(uint64_t* array, uint8_t length)
{
  uint64_t result = 0;

  if (array)
  {
    for (uint8_t i = 0; i < length; i++)
    {
      if (array[i])
      {
        result |= 1 << i;
        result &= crcmask;
      }
    }
  }

  // printf("result is 0x%08llX\n", result);
  return result;
}


// function for elemntary operation of swapping two rows
void
CrcReverseSolver::swap_row(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t i, uint8_t j)
{
  (void)rows;

  // printf("Swapped rows %d and %d\n", i, j);
  for (uint8_t k = 0; k < cols; k++)
  {
    uint64_t src = i * cols + k;
    uint64_t dst = j * cols + k;
    uint64_t temp = mat[src];

    mat[src] = mat[dst];
    mat[dst] = temp;
  }
}


void
CrcReverseSolver::forwardElim(uint64_t* mat, uint8_t rows, uint8_t cols)
{
  uint8_t cur_row = 0;

  for (uint8_t row = 0; row < rows; row++)
  {
    // printf("seach for the rows have mat[][%d]= 1\n", row);

    for (cur_row = row; cur_row < rows; cur_row++)
    {
      if (mat[cur_row * cols + row] == 1)
      {
        // printf("find mat[%d][%d] is 1\n", cur_row, row);

        if (cur_row != row)
        {
          // printf("now swap row %d with row %d\n", cur_row, row);
          swap_row(mat, rows, cols, row, cur_row);
        }

        break;
      }
    }

    if (cur_row == rows)
    {
      printf("it seems there is no mat[%d][%d] = 1\n", row, row);
      free_variables[row] = 1;
      free_rows.push_back(row);
      free_variables_counter += 1;
      continue;
    }

    for (int i = row + 1; i < rows; i++)
    {
      if (mat[i * cols + row] == 1)
      {
        // printf("xor row %d with row %d\n", row, i);
        xor_row(mat, rows, cols, row, i);
      }
    }

    // dumpMatrix(mat, rows, cols); // for matrix state
    // printf("\n\n");
  }

  // dumpMatrix(mat, rows, cols); // for matrix state
} // CrcReverseSolver::forwardElim


void
CrcReverseSolver::backSub(uint64_t* mat, uint8_t rows, uint8_t cols)
{
  uint64_t* x = (uint64_t*)::operator new(rows * sizeof(uint64_t));   //

  /*
   * Start calculating from last equation up to the
   * first
   */

  for (int i = rows - 1; i >= 0; i--)
  {
    /* start with the RHS of the equation */
    x[i] = mat[i * cols + rows];

    /*
     * Initialize j to i+1 since matrix is upper
     * triangular
     */
    for (int j = i + 1; j < rows; j++)
    {
      /*
       * subtract all the lhs values
       * except the coefficient of the variable
       * whose value is being calculated
       */
      x[i] ^= (mat[i * cols + j] * x[j]);
    }

    /*
     * divide the RHS by the coefficient of the
     * unknown being calculated
     */

    // x[i] = x[i] / mat[i][i];
  }

  // printf("\nSolution for the system:\n");

  for (int i = 0; i < rows; i++)
  {
    // printf("0x%llX\n", x[i]);
  }

  uint64_t result = array2Hex(x, rows);

  result &= crcmask;
  final_init_result.insert(result);
  // printf("result = 0x%llX\n",result);

  // printf("final hex is: 0x%08llX,diff is 0x%llX\n", result, result - crcinit_direct);
  // printf("reflect final hex is: 0x%08llX,diff is 0x%llX\n",
  // reflect(result, order),
  // reflect(result, order) - crcinit_direct);

// printf("result ^ init is: 0x%08llX\n", result ^ crcinit);
  delete x;
} // CrcReverseSolver::backSub


void
CrcReverseSolver::gaussianElimination(uint64_t* mat, uint8_t rows, uint8_t cols) /* reduction into r.e.f. */
{
  forwardElim(mat, rows, cols);

  for (uint8_t i = 0; i < rows; i++)
  {
    if (free_variables[i] == 1)
    {
      mat[i * cols + i] = 1;
    }
  }

  int totalsolutions = (1 << free_rows.size());

  printf("there should be total %d possible solutions\n", totalsolutions);
  // dumpMatrix(mat, rows, cols);

  for (int index = 0; index < totalsolutions; index++)
  {
    int bitseq = 0;
    uint64_t* t = (uint64_t*)::operator new(rows * cols * sizeof(uint64_t));

    memcpy(t, mat, rows * cols * sizeof(uint64_t));

    for (auto const& value:free_rows)
    {
      t[value * cols + (cols - 1)] ^= BIT_VAL(index, (free_rows.size() - bitseq - 1));
      bitseq++;
      // delete t;
    }

    backSub(t, rows, cols);
    // dumpMatrix(t,rows,cols);
    // printf("\n\n");
  }

  printf("There are total %lu unique init values found\n", final_init_result.size());

  for (auto const& value: final_init_result)
  {
    // if(value == 0x8765C3FF)
    printf("!!!! Finally found 0x%08llX :)\n", (unsigned long long)value);
  }

  /* get solution to system and print it using
     backward substitution */
  // backSub(mat, rows, cols);
} // CrcReverseSolver::gaussianElimination
