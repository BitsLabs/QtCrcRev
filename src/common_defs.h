/*
 * =============================================================================
 * NOTICE: THIS SOFTWARE IS CONFIDENTIAL AND PROPRIETARY PROPERTY OF
 * Larixsoft, INC.
 * (c) Copyright 2019 Larixsoft, Inc. All rights reserved.
 *
 * name: sumx_defs.h
 * date: 12/7/2019
 * =============================================================================
 */
#pragma once

#include <QtCore/qglobal.h>
#include <QMetaType>


#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
  TypeName(const TypeName&) = delete;      \
  TypeName&operator=(const TypeName&) = delete


enum class DataType
{
  kDATATYPE_HEX_ENCODED,
  kDATATYPE_ASCII_ENCODED,
  kDATATYPE_UNKNOWN
};


enum class NumeralSystem
{
  kNUMERAL_SYSTEM_HEX,
  kNUMERAL_SYSTEM_DEC,
  kNUMERAL_SYSTEM_OCT,
  kNUMERAL_SYSTEM_BIN,
  kNUMERAL_SYSTEM_NONE
};


// INDENT_DISABLE
Q_DECLARE_METATYPE(DataType)
Q_DECLARE_METATYPE(NumeralSystem)
// INDENT_ENABLE
