/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it
 * under the  terms  of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#pragma once

#include <set>

class CrcReverseSolver
{
public:
  uint8_t            order;
  uint64_t           polynom;
  uint64_t           crcinit;
  uint64_t           crcxor;
  bool               refin;
  bool               refout;
  std::set<uint64_t> final_init_result;

private:
  uint64_t             crcmask;
  uint64_t             msbmask;
  uint64_t             crcinit_direct;
  uint64_t             crcinit_nondirect;
  uint64_t             crctab[256];
  uint64_t*            t1;
  uint64_t*            t2;
  uint64_t*            free_variables;
  std::vector<uint8_t> free_rows;
  uint8_t              free_variables_counter;
  uint64_t*            candicate_mats;

public:
  CrcReverseSolver();
  ~CrcReverseSolver();
  CrcReverseSolver(uint8_t  order_val,
                   uint64_t polynom_val,
                   uint64_t crcinit_val,
                   uint64_t crcxor_val,
                   bool     refin_val,
                   bool     refout_val);

  uint64_t        swap(uint64_t x);
  void            generate_crc_table();
  uint64_t        crctablefast(uint8_t* p, uint64_t len);
  uint64_t        crctable(uint8_t* p, uint64_t len);
  uint64_t        crcbitbybit(uint8_t* p, uint64_t len);
  uint64_t        crcbitbybitfast(uint8_t* p, uint64_t len);

  uint64_t        calculateCrcValue(uint8_t* p, uint64_t len);
  uint64_t        calculateTnI_Value(uint8_t* p, uint64_t len);
  uint64_t        calculateT2(uint8_t* p, uint64_t len);

  void            calculateInit();
  void            calculateTM(uint64_t* mat, uint8_t rows, uint8_t cols, uint64_t len);
  void            calculateTM2(uint64_t* mat, uint8_t rows, uint8_t cols, uint64_t len);
  void            fillMatrixColumns(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t mcol, uint64_t val);

  static void     dumpMatrix(uint64_t* mat, uint8_t rows, uint8_t cols);

  void            forwardElim(uint64_t* mat, uint8_t rows, uint8_t cols);
  void            backSub(uint64_t* mat, uint8_t rows, uint8_t cols);
  void            gaussianElimination(uint64_t* mat, uint8_t rows, uint8_t cols);
  void            swap_row(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t i, uint8_t j);
  void            xor_row(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t from, uint8_t to);
  uint64_t        array2Hex(uint64_t* array, uint8_t length);
  uint64_t        bit_by_bit_fast(uint8_t* in_data, uint8_t len);
  uint64_t        calculateT3(uint8_t* in_data, uint8_t len);
  void            calculateTnMatrix3(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t len);
  void            calculateTnMatrix3WithInit(uint64_t* mat, uint8_t rows, uint8_t cols, uint8_t len, uint64_t init);
  uint64_t        calculateTWithInit(uint8_t len, uint64_t init);
  void            MaxtrixXor(uint64_t* mat1, uint64_t* max2, uint64_t* result, uint8_t cols, uint8_t rows);

  static uint64_t reflect(uint64_t crc, uint8_t bitnum);

#if 0
  static uint64_t MatrixMultiplyVector(uint64_t* m, uint64_t v, uint8_t order);
  static uint64_t MatrixMultiplyVector2(uint64_t* m, uint64_t v, uint8_t rows, uint8_t cols);
#endif
}; // class CrcReverseSolver
