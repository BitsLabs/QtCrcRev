// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <QtGlobal>
#include <QMetaType>


/// Macro used to disable the copy and assignment constructor
#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&) = delete;      \
  TypeName& operator=(const TypeName&) = delete

/// List of input data type, case insensitive
enum class CrcDataType : quint8
{
  kDATATYPE_HEX_STRING    = 0,  ///< applied to both file input and direct input, only 0-9 and A-F are allowed.
  kDATATYPE_ASCII_STRING  = 1,  ///< applied to both file input and direct input, EOL will be ignored, all other whitespaces remain.
  kDATATYPE_BINARY_STRING = 2,  ///< applied to direct input only, only 0 and 1 are allowed.
  kDATATYPE_BINARY_DATA   = 3,  ///< applied to file input only, read by bytes.
  kDATATYPE_UNKNOWN       = 4   ///< unknown format, not supported.
};


enum class CrcSolverState : quint8
{
  kSTATE_NULL    = 0,
  kSTATE_READY   = 1,
  kSTATE_PAUSED  = 2,
  kSTATE_WORKING = 3,
  kSTATE_UNKNOWN = 4
};


Q_DECLARE_METATYPE(CrcDataType)
