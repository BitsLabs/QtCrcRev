#ifndef RCRCCALCULATOR_H
#define RCRCCALCULATOR_H

#include "crcsolver.h"
#include <vector>

struct RcTab
{
  std::vector<CRCSolver> matched;
  QString                base_dir;
  QString                curr_file;
  QString                raw_string;
  QByteArray             formated_bytes;
  QString                nows_string;
  CcDataType             data_type;
  bool                   ignore_ws;
  bool                   hex_ascii_view;
};

#endif // RCRCCALCULATOR_H
