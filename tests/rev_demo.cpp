// ----------------------------------------------------------------------------
// CrcReverseSolver tester v1.3 written on 4th of February 2003 by Sven Reifegerste (zorc/reflex)
// This is the complete compilable C program, consisting only of this .c file.
// No guarantee for any mistakes.
//
// changes to CrcReverseSolver tester v1.2:
//
// - remove unneccessary (!(polynomial&1)) test for invalid polynoms
// (now also XMODEM parameters 0x8408 work in c-code as they should)
//
// changes to CrcReverseSolver tester v1.1:
//
// - include an crc&0crcmask after converting non-direct to direct initial
// value to avoid overflow
//
// changes to CrcReverseSolver tester v1.0:
//
// - most int's were replaced by uint64_t's to allow longer input strings
// and avoid overflows and unnecessary type-casting's
// ----------------------------------------------------------------------------

// includes:

#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <vector>
#include <string>
#include <set>
#include <bitset>
// CrcReverseSolver parameters (default values are for CrcReverseSolver-32):

#define BIT_VAL(val, bit)    (((val) >> (bit)) & (1ul))
using namespace std;

typedef struct
{
  uint8_t *data1;
  uint64_t data1_len;
  uint64_t crc1;
  uint8_t *data2;
  uint64_t data2_len;
  uint64_t crc2;
  uint8_t  width;
  uint64_t polynomial;
  bool     reflectIn;
  bool     reflectOut;
} CrcSearchParams;


class CrcReverseSolver
{
public:
  CrcReverseSolver() = default;
  ~CrcReverseSolver();
  CrcReverseSolver(int      order_val,
                   uint64_t polynom_val,
                   uint64_t crcinit_val,
                   uint64_t crcxor_val,
                   int      refin_val,
                   int      refout_val);

  CrcReverseSolver(const CrcSearchParams& search_param);
  void     run();
  uint64_t calculateCrcValue(uint8_t* p, uint64_t len);
  uint64_t crcbitbybitfast(uint8_t* p, uint64_t len);

private:
  uint64_t    swap(uint64_t x);
  void        generate_crc_table();
  void        updateXorInValue(uint64_t val);
  void        updateXorOutValue(uint64_t val);
  uint64_t    calculateHomogeneousCrc(uint8_t* p, uint64_t len);
  uint64_t    calculateHomogeneousCrcBitByBit(uint8_t* p, uint64_t len);
  uint64_t    crctablefastWithXorInOut(uint8_t* p, uint64_t len, uint64_t xor_in, uint64_t xor_out);
  uint64_t    crctablefast(uint8_t* p, uint64_t len);
  uint64_t    calculateTnI_Value(uint8_t* p, uint64_t len);
  uint64_t    calculateTnIValueWithXorIn(uint64_t len, uint64_t xor_in);
  uint64_t    calculateTnIValueWithXorInBitbyBit(uint64_t len, uint64_t xor_in);
  uint64_t    crcbitbybitfastWithXorInXorOut(uint8_t* p, uint64_t len, uint64_t xor_in, uint64_t xor_out);
  void        fillMatrixCol(uint64_t* mat, int rows, int cols, int mcol, uint64_t val);

  static void dumpMatrix(uint64_t* mat, int rows, int cols);

  void        forwardElim(uint64_t* mat, int rows, int cols);
  void        backSub(uint64_t* mat, int rows, int cols);
  void        gaussianElimination(uint64_t* mat, int rows, int cols);
  void        swap_row(uint64_t* mat, int rows, int cols, int i, int j);
  void        xor_row(uint64_t* mat, int rows, int cols, int from, int to);
  uint64_t    array2Hex(uint64_t* array, int length);
  uint64_t    calculateT3(char* in_data, int len);
  void        calculateTnMatrix3(uint64_t* mat, int rows, int cols, int len);
  uint64_t    Reflect(uint64_t crc, int bitnum);

private:
  int                width;
  uint64_t           polynomial;
  uint64_t           xorIn;
  uint64_t           xorOut;
  bool               reflectIn;
  bool               reflectOut;
  std::set<uint64_t> xorInCandidates;
  CrcSearchParams    searchParams;
  bool               xorInUpdated = false;
  bool               xorOutUpdated = false;
  uint64_t           crcmask;
  uint64_t           msbmask;
  uint64_t           crctab[256];
  uint64_t*          free_variables;
  std::vector<int>   free_rows;
  int                free_variables_counter;
  // uint64_t*          candicate_mats;
}; // class CrcReverseSolver


CrcReverseSolver::CrcReverseSolver(const CrcSearchParams& search_param)
  : searchParams(search_param)
  , width(search_param.width)
  , polynomial(search_param.polynomial)
  , xorIn(0)
  , xorOut(0)
  , reflectIn(search_param.reflectIn)
  , reflectOut(search_param.reflectOut)
  , free_variables_counter(0)
{
  xorInUpdated = false;
  xorOutUpdated = false;
  msbmask = (uint64_t)1 << (width - 1);
  crcmask = ((msbmask - 1) << 1) | 1;


  // check parameters

  if ((width < 1) || (width > 64))
  {
    printf("ERROR, invalid width, it must be between 1..64.\n");
    return;
  }

  if (polynomial != (polynomial & crcmask))
  {
    printf("ERROR, invalid polynomial.\n");
    return;
  }

  if (xorIn != (xorIn & crcmask))
  {
    printf("ERROR, invalid xorIn.\n");
    return;
  }

  if (xorOut != (xorOut & crcmask))
  {
    printf("ERROR, invalid xorOut.\n");
    return;
  }

  int var_size = width * sizeof(uint64_t);

  free_variables = (uint64_t*)::operator new(var_size);
  memset(free_variables, 0, width * sizeof(uint64_t));
  generate_crc_table();
}


CrcReverseSolver::CrcReverseSolver(int      order_val,
                                   uint64_t polynom_val,
                                   uint64_t crcinit_val,
                                   uint64_t crcxor_val,
                                   int      refin_val,
                                   int      refout_val)
  : width(order_val)
  , polynomial(polynom_val)
  , xorIn(crcinit_val)
  , xorOut(crcxor_val)
  , reflectIn(refin_val)
  , reflectOut(refout_val)
  , free_variables_counter(0)
{
  msbmask = (uint64_t)1 << (width - 1);
  crcmask = ((msbmask - 1) << 1) | 1;
  xorInUpdated = true;
  xorOutUpdated = true;

  // check parameters

  if ((width < 1) || (width > 64))
  {
    printf("ERROR, invalid width, it must be between 1..64.\n");
    return;
  }

  if (polynomial != (polynomial & crcmask))
  {
    printf("ERROR, invalid polynomial.\n");
    return;
  }

  if (xorIn != (xorIn & crcmask))
  {
    printf("ERROR, invalid xorIn.\n");
    return;
  }

  if (xorOut != (xorOut & crcmask))
  {
    printf("ERROR, invalid xorOut.\n");
    return;
  }

  int var_size = width * sizeof(uint64_t);

  free_variables = (uint64_t*)::operator new(var_size);
  memset(free_variables, 0, width * sizeof(uint64_t));
  generate_crc_table();
}


CrcReverseSolver::~CrcReverseSolver()
{
  if (free_variables)
  {
    delete free_variables;
    free_variables = nullptr;
  }
}


void
CrcReverseSolver::run()
{
  printf("string1 = \"%s\"\n", (char*)searchParams.data1);

  uint64_t C1 = searchParams.crc1;

  printf("     C1 = 0x%llX\n", C1);

  uint64_t D1 = calculateHomogeneousCrcBitByBit(searchParams.data1, searchParams.data1_len);

  printf("     D1 = 0x%llX\n", D1);

  printf("string2 = \"%s\"\n", (char*)searchParams.data2);

  uint64_t C2 = searchParams.crc2;

  printf("     C2 = 0x%llX\n", C2);

  uint64_t D2 = calculateHomogeneousCrcBitByBit(searchParams.data2, searchParams.data2_len);

  printf("     D2 = 0x%llX\n", D2);

  int rows = searchParams.width; // crc1c.width;
  int cols = rows + 1;           // crc1c.width + 1;
  // calculateCrcValue Tn Matrix for message 1
  uint64_t* Tn1 = (uint64_t*)::operator new(rows * cols * sizeof(uint64_t));

  memset(Tn1, 0, rows * cols * sizeof(uint64_t));
  calculateTnMatrix3(Tn1, rows, cols, searchParams.data1_len);

  // calculateCrcValue Tn Matrix for message 2
  uint64_t* Tn2 = (uint64_t*)::operator new(rows * cols * sizeof(uint64_t));

  memset(Tn2, 0, rows * cols * sizeof(uint64_t));
  calculateTnMatrix3(Tn2, rows, cols, searchParams.data2_len);

  uint64_t* M = (uint64_t*)::operator new(rows * cols * sizeof(uint64_t));

  memset(M, 0, rows * cols * sizeof(uint64_t));

  // M = Tn1 ^ Tn2
  for (int i = 0; i < rows; i++)
  {
    for (int j = 0; j < cols; j++)
    {
      M[i * cols + j] = Tn1[i * cols + j] ^ Tn2[i * cols + j];
    }
  }

  uint64_t K = C1 ^ C2 ^ D1 ^ D2;

  if (reflectOut)
  {
    K = Reflect(K, width);
  }

  fillMatrixCol(M, searchParams.width, searchParams.width + 1, searchParams.width, K);
  gaussianElimination(M, rows, cols);

  for (uint64_t init : xorInCandidates)
  {
    printf("checking init: 0x%llx ...\n", init);

    uint64_t xor_val = 0;

    // solver.updateXorInValue(init);
    // uint64_t Tn2I = calculateTnIValueWithXorIn(searchParams.data2_len, init);
    uint64_t Tn2I = calculateTnIValueWithXorInBitbyBit(searchParams.data2_len, init);

    // printf("Tn2I = 0x%llX, Tn2I2 = 0x%llX\n", Tn2I, Tn2I2);

    if (reflectIn)
    {
      init = Reflect(init, width);

      xor_val = C2 ^ D2 ^ Tn2I;

      // printf("reflected init: 0x%llX    final: 0x%llx\n", init, final);

      if (reflectOut)
      {
        xor_val = Reflect(xor_val, width);
        // printf("reflected init: 0x%llX   reflected final: 0x%llx\n", init, final);
      }
    }
    else
    {
      xor_val = C2 ^ D2 ^ Tn2I;

      // printf("init: 0x%llX    final: 0x%llx\n", init, final);

      if (reflectOut)
      {
        xor_val = Reflect(xor_val, width);
        // printf("init: 0x%llX   reflected final: 0x%llx\n", init, final);
      }
    }

    printf("xor out: 0x%llX\n", xor_val);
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


uint64_t
CrcReverseSolver::Reflect(uint64_t crc, int bitnum)
{
  uint64_t res = crc & 0x01;

  for (int i = 0; i < bitnum - 1; i++)
  {
    crc >>= 1;
    res = (res << 1) | (crc & 0x01);
  }

  return res;
}


void
CrcReverseSolver::generate_crc_table()
{
  int i, j;
  uint64_t bit, crc;

  for (i = 0; i < 256; i++)
  {
    crc = (uint64_t)i;

    if (reflectIn)
    {
      crc = Reflect(crc, 8);
    }

    crc <<= width - 8;

    for (j = 0; j < 8; j++)
    {
      bit = crc & msbmask;
      crc <<= 1;

      if (bit)
      {
        crc ^= polynomial;
      }
    }

    if (reflectIn)
    {
      crc = Reflect(crc, width);
    }

    crc &= crcmask;
    crctab[i] = crc;
  }
}


void
CrcReverseSolver::updateXorInValue(uint64_t val)
{
  xorIn = val;
  xorInUpdated = true;
}


void
CrcReverseSolver::updateXorOutValue(uint64_t val)
{
  xorOut = val;
  xorOutUpdated = true;
}


#if 1
uint64_t
CrcReverseSolver::crctablefastWithXorInOut(uint8_t* p, uint64_t len, uint64_t xor_in, uint64_t xor_out)
{
  // fast lookup table algorithm without augmented zero bytes, e.g. used in pkzip.
  // only usable with polynomial orders of 8, 16, 24 or 32.

  uint64_t crc = xor_in;

  if (reflectIn)
  {
    crc = Reflect(crc, width);
  }

  if (!reflectIn)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (width - 8)) & 0xff) ^ *p++];
    }
  }
  else
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff) ^ *p++];
    }
  }

  if (reflectOut ^ reflectIn)
  {
    crc = Reflect(crc, width);
  }

  crc ^= xor_out;
  crc &= crcmask;

  return crc;
} // CrcReverseSolver::crctablefast


uint64_t
CrcReverseSolver::crctablefast(uint8_t* p, uint64_t len)
{
  // fast lookup table algorithm without augmented zero bytes, e.g. used in pkzip.
  // only usable with polynomial orders of 8, 16, 24 or 32.
  if ((xorInUpdated == false) || (xorOutUpdated == false))
  {
    printf("you need update xorIn and xorOut value first\n");
    return 0;
  }

  uint64_t crc = xorIn;

  if (reflectIn)
  {
    crc = Reflect(crc, width);
  }

  if (!reflectIn)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (width - 8)) & 0xff) ^ *p++];
    }
  }
  else
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff) ^ *p++];
    }
  }

  if (reflectOut ^ reflectIn)
  {
    crc = Reflect(crc, width);
  }

  crc ^= xorOut;
  crc &= crcmask;

  return crc;
} // CrcReverseSolver::crctablefast


#endif
void
CrcReverseSolver::calculateTnMatrix3(uint64_t* mat, int rows, int cols, int len)
{
  for (int k = 0; k < width; k++)
  {
    uint64_t reg = ((uint64_t)1 << k);

    for (int j = 0; j < len; j++)
    {
      char octet = 0;

      if (reflectIn)
      {
        octet = Reflect(octet, 8);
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
          reg ^= polynomial;
        }
      }

      reg &= crcmask;
    }

    fillMatrixCol(mat, rows, cols, k, reg);
  }
}


uint64_t
CrcReverseSolver::calculateT3(char* in_data, int len)
{
  (void)in_data;

  if (xorInUpdated == false)
  {
    printf("you need update xorIn first\n");
    return 0;
  }

  uint64_t reg = xorIn;

  for (int j = 0; j < len; j++)
  {
    char octet = 0;    // in_data[j];

    if (reflectIn)
    {
      octet = Reflect(octet, 8);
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
        reg ^= polynomial;
      }
    }

    reg &= crcmask;
  }

  if (reflectOut)
  {
    reg = Reflect(reg, width);
  }

  return reg;
} // CrcReverseSolver::calculateT3


#if 1
uint64_t
CrcReverseSolver::calculateHomogeneousCrc(uint8_t* p, uint64_t len)
{
  return crctablefastWithXorInOut((uint8_t*)p, len, (uint64_t)0, (uint64_t)0);
}


#endif

uint64_t
CrcReverseSolver::calculateHomogeneousCrcBitByBit(uint8_t* p, uint64_t len)
{
  return crcbitbybitfastWithXorInXorOut((uint8_t*)p, len, (uint64_t)0, (uint64_t)0);
}


#if 1
uint64_t
CrcReverseSolver::calculateCrcValue(uint8_t* p, uint64_t len)
{
  return crctablefast((uint8_t*)p, len);
}


#endif

uint64_t
CrcReverseSolver::calculateTnIValueWithXorInBitbyBit(uint64_t len, uint64_t xor_in)
{
  uint64_t i, j, c, bit;
  uint64_t crc = xor_in;

  for (i = 0; i < len; i++)
  {
    c = (uint64_t)0;

    if (reflectIn)
    {
      c = Reflect(c, 8);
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
        crc ^= polynomial;
      }
    }
  }

  if (reflectOut)
  {
    crc = Reflect(crc, width);
  }

  crc &= crcmask;
  return crc;
}


uint64_t
CrcReverseSolver::calculateTnIValueWithXorIn(uint64_t len, uint64_t xor_in)
{
  uint64_t crc = xor_in;

  if (reflectIn)
  {
    crc = Reflect(crc, width);
  }

  if (!reflectIn)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (width - 8)) & 0xff)];
      crc &= crcmask;
    }
  }
  else
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff)];
      crc &= crcmask;
    }
  }

  return crc;
}


uint64_t
CrcReverseSolver::calculateTnI_Value(uint8_t* p, uint64_t len)
{
  (void)p;

  if (xorInUpdated == false)
  {
    printf("you need update xorIn value first\n");
    return 0;
  }

  uint64_t crc = xorIn;

  if (reflectIn)
  {
    crc = Reflect(crc, width);
  }

  if (!reflectIn)
  {
    while (len--)
    {
      crc = (crc << 8) ^ crctab[((crc >> (width - 8)) & 0xff)];
      crc &= crcmask;
    }
  }
  else
  {
    while (len--)
    {
      crc = (crc >> 8) ^ crctab[(crc & 0xff)];
      crc &= crcmask;
    }
  }

  return crc;
}


void
CrcReverseSolver::fillMatrixCol(uint64_t* mat, int rows, int cols, int col, uint64_t val)
{
  for (int row = 0; row < rows; row++)
  {
    int pos = row * cols + col;

    mat[pos] = BIT_VAL(val, (rows - 1 - row));
  }
}


void
CrcReverseSolver::dumpMatrix(uint64_t* mat, int rows, int cols)
{
  if (mat)
  {
    for (int r = 0; r < rows; r++)
    {
      for (int c = 0; c < cols; c++)
      {
        int pos = r * cols + c;

        printf("%1d ", (int)mat[pos]);
      }

      printf("\n");
    }
  }

  printf("\n");
}


void
CrcReverseSolver::xor_row(uint64_t* mat, int rows, int cols, int from, int to)
{
  (void)rows;

  for (int k = 0; k < cols; k++)
  {
    int src = from * cols + k;
    int dst = to * cols + k;

    mat[dst] ^= mat[src];
  }
}


uint64_t
CrcReverseSolver::array2Hex(uint64_t* array, int length)
{
  uint64_t result = 0;

  if (array)
  {
    for (int i = 0; i < length; i++)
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
CrcReverseSolver::swap_row(uint64_t* mat, int rows, int cols, int i, int j)
{
  (void)rows;

  // printf("Swapped rows %d and %d\n", i, j);
  for (int k = 0; k < cols; k++)
  {
    int src = i * cols + k;
    int dst = j * cols + k;
    uint64_t temp = mat[src];

    mat[src] = mat[dst];
    mat[dst] = temp;
  }
}


void
CrcReverseSolver::forwardElim(uint64_t* mat, int rows, int cols)
{
  int cur_row = 0;

  for (int row = 0; row < rows; row++)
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
  return;
} // CrcReverseSolver::forwardElim


void
CrcReverseSolver::backSub(uint64_t* mat, int rows, int cols)
{
  uint64_t* x = (uint64_t*)::operator new(rows * sizeof(uint64_t));   //

  // An
  // array
  // to
  // store
  // solution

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
  xorInCandidates.insert(result);
  // printf("result = 0x%llX\n",result);

  // printf("final hex is: 0x%08llX,diff is 0x%llX\n", result, result - crcinit_direct);
  // printf("Reflect final hex is: 0x%08llX,diff is 0x%llX\n",
  // Reflect(result, width),
  // Reflect(result, width) - crcinit_direct);

// printf("result ^ init is: 0x%08llX\n", result ^ xorIn);
  delete x;
} // CrcReverseSolver::backSub


void
CrcReverseSolver::gaussianElimination(uint64_t* mat, int rows, int cols) /* reduction into r.e.f. */
{
  forwardElim(mat, rows, cols);

#if 1
  for (int i = 0; i < rows; i++)
  {
    if (free_variables[i] == 1)
    {
      mat[i * cols + i] = 1;
    }
  }
#else
  for (auto const& value:free_rows)
  {
    mat[value * cols + value] = 1;
  }
#endif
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

  printf("There are total %lu unique init values found\n", xorInCandidates.size());

  for (auto const& value: xorInCandidates)
  {
    printf("!!!! Finally found 0x%08llX :)\n", value);
  }

  /* get solution to system and print it using
     backward substitution */
  // backSub(mat, rows, cols);
} // CrcReverseSolver::gaussianElimination


uint64_t
CrcReverseSolver::crcbitbybitfastWithXorInXorOut(uint8_t* p, uint64_t len, uint64_t xor_in, uint64_t xor_out)
{
  uint64_t i, j, c, bit;
  uint64_t crc = xor_in;

  for (i = 0; i < len; i++)
  {
    c = (uint64_t)*p++;

    if (reflectIn)
    {
      c = Reflect(c, 8);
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
        crc ^= polynomial;
      }
    }
  }

  if (reflectOut)
  {
    crc = Reflect(crc, width);
  }

  crc ^= xor_out;
  crc &= crcmask;

  return crc;
}


uint64_t
CrcReverseSolver::crcbitbybitfast(uint8_t* p, uint64_t len)
{
  // fast bit by bit algorithm without augmented zero bytes.
  // does not use lookup table, suited for polynom orders between 1...32.
  if ((xorInUpdated == false) || (xorOutUpdated == false))
  {
    printf("you need update xorIn value before calling this function\n");
    return 0;
  }

  uint64_t i, j, c, bit;
  uint64_t crc = xorIn;

  for (i = 0; i < len; i++)
  {
    c = (uint64_t)*p++;

    if (reflectIn)
    {
      c = Reflect(c, 8);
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
        crc ^= polynomial;
      }
    }
  }

  if (reflectOut)
  {
    crc = Reflect(crc, width);
  }

  crc ^= xorOut;
  crc &= crcmask;

  return crc;
}


// width=16 poly=0x1dcf init=0xffff reflectIn=false reflectOut=false xorout=0xffff check=0xa819 residue=0xe394 name="CrcReverseSolver-16/PROFIBUS"
// width=16 poly=0x1021 init=0xb2aa reflectIn=true reflectOut=true xorout=0x0000 check=0x63d0 residue=0x0000 name="CrcReverseSolver-16/RIELLO"
// width=24 poly=0x00065b init=0x555555 reflectIn=true reflectOut=true xorout=0x000000 check=0xc25a56 residue=0x000000 name="CrcReverseSolver-24/BLE"
// width=24 poly=0x5d6dcb init=0xfedcba reflectIn=false reflectOut=false xorout=0x000000 check=0x7979bd residue=0x000000 name="CrcReverseSolver-24/FLEXRAY-A"
// width=24 poly=0x5d6dcb init=0xabcdef reflectIn=false reflectOut=false xorout=0x000000 check=0x1f23b8 residue=0x000000 name="CrcReverseSolver-24/FLEXRAY-B"
// width=24 poly=0x328b63 init=0xffffff reflectIn=false reflectOut=false xorout=0xffffff check=0xb4f3e6 residue=0x144e63 name="CrcReverseSolver-24/INTERLAKEN"
// width=24 poly=0x864cfb init=0x000000 reflectIn=false reflectOut=false xorout=0x000000 check=0xcde703 residue=0x000000 name="CrcReverseSolver-24/LTE-A"
// width=24 poly=0x800063 init=0x000000 reflectIn=false reflectOut=false xorout=0x000000 check=0x23ef52 residue=0x000000 name="CrcReverseSolver-24/LTE-B"
// width=24 poly=0x864cfb init=0xb704ce reflectIn=false reflectOut=false xorout=0x000000 check=0x21cf02 residue=0x000000 name="CrcReverseSolver-24/OPENPGP"
// width=24 poly=0x800063 init=0xffffff reflectIn=false reflectOut=false xorout=0xffffff check=0x200fa5 residue=0x800fe3 name="CrcReverseSolver-24/OS-9"
// width=30 poly=0x2030b9c7 init=0x3fffffff reflectIn=false reflectOut=false xorout=0x3fffffff check=0x04c34abf residue=0x34efa55a name="CrcReverseSolver-30/CDMA"
// width=31 poly=0x04c11db7 init=0x7fffffff reflectIn=false reflectOut=false xorout=0x7fffffff check=0x0ce9e46c residue=0x4eaf26f1 name="CrcReverseSolver-31/PHILIPS"

int
main()
{
  const uint8_t string1[] = { "123456789ABCDEFGHIJLKUM" };
  const uint8_t string2[] = { "123456789SSDFD" };

// const uint8_t string3[] = { "234567890" };

  // test program for checking four different CrcReverseSolver computing types that are:
  // crcbit(), crcbitfast(), crctable() and crctablefast(), see above.
  // parameters are at the top of this program.
  // Result will be printed on the console.
  int Width = 64;
  uint64_t Poly = 0x42F0E1EBA9EA3693;
  uint64_t Init = 0xFFFFFFFFFFFFFFFF;
  uint64_t Final = 0xFFFFFFFFFFFFFFFF;
  int RefIn = 1;
  int RefOut = 1;


  printf("===================================\n");
  printf("width  = %d\n", Width);
  printf("poly   = 0x%08llX\n", Poly);
  printf("init   = 0x%08llX\n", Init);
  printf("final  = 0x%08llX\n", Final);
  printf("reflectIn  = %d\n", RefIn);
  printf("reflectOut = %d\n", RefOut);
  printf("===================================\n\n");


// search for Init and Xors

  // if 1
  // know parameters:
  // 1. input string and len
  // 2. crc value;
  // 3. width
  // 4. poly
  // 5. reflectIn
  // 6. reflectOut

#if 1
  CrcSearchParams param;
  param.data1 = (uint8_t*)&string1[0];
  param.data1_len = strlen((char*)string1);
  param.crc1 = 0x1B19498B;

  param.data2 = (uint8_t*)&string2[0];
  param.data2_len = strlen((char*)string2);
  param.crc2 = 0x4E13995B;

  param.width = 31;
  param.polynomial = 0x04c11db7;
  param.reflectIn = true;
  param.reflectOut = true;

  CrcReverseSolver solver(param);
  solver.run();
#else
  CrcReverseSolver solver(Width, Poly, Init, Final, RefIn, RefOut);
  auto crc1 = solver.calculateCrcValue((uint8_t*)string1, strlen((char*)string1));
  auto crc2 = solver.crcbitbybitfast((uint8_t*)string1, strlen((char*)string1));
  printf("crc1 = 0x%llX crc2 = 0x%llX \n", crc1, crc2);
#endif
  return 0;
} /* main */
