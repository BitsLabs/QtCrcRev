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

#include <QtGlobal>
#include <QMetaType>

#define UNUSED_VAR(x)                (void)x

#define QUINT64_BIT_VAL(val, bit)    (((static_cast<quint64>(val)) >> (bit)) & Q_UINT64_C(1))

/// Macro used to disable the copy and assignment constructor
#define DISALLOW_COPY_AND_ASSIGN(TypeName) \
    TypeName(const TypeName&) = delete;    \
    TypeName& operator=(const TypeName&) = delete

/// List of input data type, case insensitive
enum class CrcDataType : quint8
{
    kDATATYPE_HEX_STRING    = 0, ///< applied to both file input and direct input, only 0-9 and A-F are allowed.
    kDATATYPE_ASCII_STRING  = 1, ///< applied to both file input and direct input, EOL will be ignored, all other whitespaces remain.
    kDATATYPE_BINARY_STRING = 2, ///< applied to direct input only, only 0 and 1 are allowed.
    kDATATYPE_BINARY_DATA   = 3, ///< applied to file input only, read by bytes.
    kDATATYPE_UNKNOWN       = 4 ///< unknown format, not supported.
};


/// List of supported numeral system
enum class NumeralSystem : quint8
{
    kNUMERAL_SYSTEM_HEX  = 0,   ///< Hexadecimal numerals
    kNUMERAL_SYSTEM_DEC  = 1,   ///< Decimal numerals
    kNUMERAL_SYSTEM_OCT  = 2,   ///< Octodecimal numerals
    kNUMERAL_SYSTEM_BIN  = 3,   ///< Binary numerals
    kNUMERAL_SYSTEM_NONE = 4    ///< Unsupported numerals
};


/// List of tabs
enum class TabIndex : quint8
{
    kTAB_INDEX_CRC_CALULATOR = 0,   ///< CRC Calculator tab
    kTAB_INDEX_CRC_FINDER    = 1,   ///< CRC finder tab
    kTAB_INDEX_MAX           = 2
};


enum class CrcSolverType : quint8
{
    kTYPE_CALC    = 0,
    kTYPE_FIND    = 1,
    kTYPE_UNKNOWN = 2
};


enum class CrcSolverState : quint8
{
    kSTATE_NULL    = 0,
    kSTATE_READY   = 1,
    kSTATE_PAUSED  = 2,
    kSTATE_WORKING = 3,
    kSTATE_UNKNOWN = 4
};


// INDENT_DISABLE
Q_DECLARE_METATYPE(CrcDataType)
Q_DECLARE_METATYPE(NumeralSystem)
// INDENT_ENABLE
