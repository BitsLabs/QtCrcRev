/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it
 * under
 * the  terms  of the GNU General Public License as published by the Free
 * Software
 * Foundation,  either  version  3  of the License, or (at your option) any
 * later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
 * A
 * PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#include "mainwindow.h"
#include "version.h"
#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QStandardPaths>
#include "logger.h"
#include "model.h"

namespace {
bool
options()
{
  QCommandLineParser cmdparser;

  cmdparser.setApplicationDescription("CRC calculator and reverse calculator");
  cmdparser.addHelpOption();
  cmdparser.addVersionOption();
  return false;
}


void
parseModelXMLfiles()
{
}


void
initAllCrcAlgorithms(std::shared_ptr<QMap<QString, CrcParams>> &algorithms)
{
/*INDENT_DISABLE*/
    algorithms->insert("CRC-3-GSM",           CrcParams { "CRC-3-GSM", 3, false, false, 0x0, 0x3, 0x0, 0x0, 0x0, 0x7, 0x0, 0x4, "123456789" });
    algorithms->insert("CRC-3-ROHC",          CrcParams { "CRC-3-ROHC", 3, true, true, 0x0, 0x3, 0x0, 0x7, 0x0, 0x0, 0x0, 0x6, "123456789" });
    algorithms->insert("CRC-4-INTERLAKEN",    CrcParams { "CRC-4-INTERLAKEN", 4, false, false, 0x0, 0x3, 0x0, 0xf, 0x0, 0xf, 0x0, 0xb, "123456789" });
    algorithms->insert("CRC-4-ITU",           CrcParams { "CRC-4-ITU", 4, true, true, 0x0, 0x3, 0x0, 0x0, 0x0, 0x0, 0x0, 0x7, "123456789" });
    algorithms->insert("CRC-5-EPC",           CrcParams { "CRC-5-EPC", 5, false, false, 0x0, 0x09, 0x0, 0x09, 0x0, 0x00, 0x0, 0x00, "123456789" });
    algorithms->insert("CRC-5-ITU",           CrcParams { "CRC-5-ITU", 5, true, true, 0x0, 0x15, 0x0, 0x00, 0x0, 0x00, 0x0, 0x07, "123456789" });
    algorithms->insert("CRC-5-USB",           CrcParams { "CRC-5-USB", 5, true, true, 0x0, 0x05, 0x0, 0x1f, 0x0, 0x1f, 0x0, 0x19, "123456789" });
    algorithms->insert("CRC-6-CDMA2000-A",    CrcParams { "CRC-6-CDMA2000-A", 6, false, false, 0x0, 0x27, 0x0, 0x3f, 0x0, 0x00, 0x0, 0x0d, "123456789" });
    algorithms->insert("CRC-6-CDMA2000-B",    CrcParams { "CRC-6-CDMA2000-B", 6, false, false, 0x0, 0x07, 0x0, 0x3f, 0x0, 0x00, 0x0, 0x3b, "123456789" });
    algorithms->insert("CRC-6-DARC",          CrcParams { "CRC-6-DARC", 6, true, true, 0x0, 0x19, 0x0, 0x00, 0x0, 0x00, 0x0, 0x26, "123456789" });
    algorithms->insert("CRC-6-GSM",           CrcParams { "CRC-6-GSM", 6, false, false, 0x0, 0x2f, 0x0, 0x00, 0x0, 0x3f, 0x0, 0x13, "123456789" });
    algorithms->insert("CRC-6-ITU",           CrcParams { "CRC-6-ITU", 6, true, true, 0x0, 0x03, 0x0, 0x00, 0x0, 0x00, 0x0, 0x06, "123456789" });
    algorithms->insert("CRC-7",               CrcParams { "CRC-7", 7, false, false, 0x0, 0x09, 0x0, 0x00, 0x0, 0x00, 0x0, 0x75, "123456789" });
    algorithms->insert("CRC-7-MVP",           CrcParams { "CRC-7-MVP", 7, false, false, 0x0, 0x65, 0x0, 0x00, 0x0, 0x00, 0x0, 0x1f, "123456789" });
    algorithms->insert("CRC-7-ROHC",          CrcParams { "CRC-7-ROHC", 7, true, true, 0x0, 0x4f, 0x0, 0x7f, 0x0, 0x00, 0x0, 0x53, "123456789" });
    algorithms->insert("CRC-7-UMTS",          CrcParams { "CRC-7-UMTS", 7, false, false, 0x0, 0x45, 0x0, 0x00, 0x0, 0x00, 0x0, 0x61, "123456789" });
    algorithms->insert("CRC-8",               CrcParams { "CRC-8", 8, false, false, 0x0, 0x07, 0x0, 0x00, 0x0, 0x00, 0x0, 0xf4, "123456789" });
    algorithms->insert("CRC-8-AUTOSAR",       CrcParams { "CRC-8-AUTOSAR", 8, false, false, 0x0, 0x2f, 0x0, 0xff, 0x0, 0xff, 0x0, 0xdf, "123456789" });
    algorithms->insert("CRC-8-BLUETOOTH",     CrcParams { "CRC-8-BLUETOOTH", 8, true, true, 0x0, 0xa7, 0x0, 0x00, 0x0, 0x00, 0x0, 0x26, "123456789" });
    algorithms->insert("CRC-8-CDMA2000",      CrcParams { "CRC-8-CDMA2000", 8, false, false, 0x0, 0x9b, 0x0, 0xff, 0x0, 0x00, 0x0, 0xda, "123456789" });
    algorithms->insert("CRC-8-DARC",          CrcParams { "CRC-8-DARC", 8, true, true, 0x0, 0x39, 0x0, 0x00, 0x0, 0x00, 0x0, 0x15, "123456789" });
    algorithms->insert("CRC-8-DVB-S2",        CrcParams { "CRC-8-DVB-S2", 8, false, false, 0x0, 0xd5, 0x0, 0x00, 0x0, 0x00, 0x0, 0xbc, "123456789" });
    algorithms->insert("CRC-8-EBU",           CrcParams { "CRC-8-EBU", 8, true, true, 0x0, 0x1d, 0x0, 0xff, 0x0, 0x00, 0x0, 0x97, "123456789" });
    algorithms->insert("CRC-8-GSM-A",         CrcParams { "CRC-8-GSM-A", 8, false, false, 0x0, 0x1d, 0x0, 0x00, 0x0, 0x00, 0x0, 0x37, "123456789" });
    algorithms->insert("CRC-8-GSM-B",         CrcParams { "CRC-8-GSM-B", 8, false, false, 0x0, 0x49, 0x0, 0x00, 0x0, 0xff, 0x0, 0x94, "123456789" });
    algorithms->insert("CRC-8-I-CODE",        CrcParams { "CRC-8-I-CODE", 8, false, false, 0x0, 0x1d, 0x0, 0xfd, 0x0, 0x00, 0x0, 0x7e, "123456789" });
    algorithms->insert("CRC-8-ITU",           CrcParams { "CRC-8-ITU", 8, false, false, 0x0, 0x07, 0x0, 0x00, 0x0, 0x55, 0x0, 0xa1, "123456789" });
    algorithms->insert("CRC-8-LTE",           CrcParams { "CRC-8-LTE", 8, false, false, 0x0, 0x9b, 0x0, 0x00, 0x0, 0x00, 0x0, 0xea, "123456789" });
    algorithms->insert("CRC-8-MAXIM",         CrcParams { "CRC-8-MAXIM", 8, true, true, 0x0, 0x31, 0x0, 0x00, 0x0, 0x00, 0x0, 0xa1, "123456789" });
    algorithms->insert("CRC-8-OPENSAFETY",    CrcParams { "CRC-8-OPENSAFETY", 8, false, false, 0x0, 0x2f, 0x0, 0x00, 0x0, 0x00, 0x0, 0x3e, "123456789" });
    algorithms->insert("CRC-8-ROHC",          CrcParams { "CRC-8-ROHC", 8, true, true, 0x0, 0x07, 0x0, 0xff, 0x0, 0x00, 0x0, 0xd0, "123456789" });
    algorithms->insert("CRC-8-SAE-J1850",     CrcParams { "CRC-8-SAE-J1850", 8, false, false, 0x0, 0x1d, 0x0, 0xff, 0x0, 0xff, 0x0, 0x4b, "123456789" });
    algorithms->insert("CRC-8-WCDMA",         CrcParams { "CRC-8-WCDMA", 8, true, true, 0x0, 0x9b, 0x0, 0x00, 0x0, 0x00, 0x0, 0x25, "123456789" });
    algorithms->insert("CRC-10",              CrcParams { "CRC-10", 10, false, false, 0x0, 0x233, 0x0, 0x000, 0x0, 0x000, 0x0, 0x199, "123456789" });
    algorithms->insert("CRC-10-CDMA2000",     CrcParams { "CRC-10-CDMA2000", 10, false, false, 0x0, 0x3d9, 0x0, 0x3ff, 0x0, 0x000, 0x0, 0x233, "123456789" });
    algorithms->insert("CRC-10-GSM",          CrcParams { "CRC-10-GSM", 10, false, false, 0x0, 0x175, 0x0, 0x000, 0x0, 0x3ff, 0x0, 0x12a, "123456789" });
    algorithms->insert("CRC-11",              CrcParams { "CRC-11", 11, false, false, 0x0, 0x385, 0x0, 0x01a, 0x0, 0x000, 0x0, 0x5a3, "123456789" });
    algorithms->insert("CRC-11-UMTS",         CrcParams { "CRC-11-UMTS", 11, false, false, 0x0, 0x307, 0x0, 0x000, 0x0, 0x000, 0x0, 0x061, "123456789" });
    algorithms->insert("CRC-12-CDMA2000",     CrcParams { "CRC-12-CDMA2000", 12, false, false, 0x0, 0xf13, 0x0, 0xfff, 0x0, 0x000, 0x0, 0xd4d, "123456789" });
    algorithms->insert("CRC-12-DECT",         CrcParams { "CRC-12-DECT", 12, false, false, 0x0, 0x80f, 0x0, 0x000, 0x0, 0x000, 0x0, 0xf5b, "123456789" });
    algorithms->insert("CRC-12-GSM",          CrcParams { "CRC-12-GSM", 12, false, false, 0x0, 0xd31, 0x0, 0x000, 0x0, 0xfff, 0x0, 0xb34, "123456789" });
    algorithms->insert("CRC-12-UMTS",         CrcParams { "CRC-12-UMTS", 12, false, true, 0x0, 0x80f, 0x0, 0x000, 0x0, 0x000, 0x0, 0xdaf, "123456789" });
    algorithms->insert("CRC-13-BBC",          CrcParams { "CRC-13-BBC", 13, false, false, 0x0, 0x1cf5, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x04fa, "123456789" });
    algorithms->insert("CRC-14-DARC",         CrcParams { "CRC-14-DARC", 14, true, true, 0x0, 0x0805, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x082d, "123456789" });
    algorithms->insert("CRC-14-GSM",          CrcParams { "CRC-14-GSM", 14, false, false, 0x0, 0x202d, 0x0, 0x0000, 0x0, 0x3fff, 0x0, 0x30ae, "123456789" });
    algorithms->insert("CRC-15",              CrcParams { "CRC-15", 15, false, false, 0x0, 0x4599, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x059e, "123456789" });
    algorithms->insert("CRC-15-MPT1327",      CrcParams { "CRC-15-MPT1327", 15, false, false, 0x0, 0x6815, 0x0, 0x0000, 0x0, 0x0001, 0x0, 0x2566, "123456789" });
    algorithms->insert("CRC-16-ARC",          CrcParams { "CRC-16-ARC", 16, true, true, 0x0, 0x8005, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0xbb3d, "123456789" });
    algorithms->insert("CRC-16-AUG-CCITT",    CrcParams { "CRC-16-AUG-CCITT", 16, false, false, 0x0, 0x1021, 0x0, 0x1d0f, 0x0, 0x0000, 0x0, 0xe5cc, "123456789" });
    algorithms->insert("CRC-16-BUYPASS",      CrcParams { "CRC-16-BUYPASS", 16, false, false, 0x0, 0x8005, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0xfee8, "123456789" });
    algorithms->insert("CRC-16-CCITT-FALSE",  CrcParams { "CRC-16-CCITT-FALSE", 16, false, false, 0x0, 0x1021, 0x0, 0xffff, 0x0, 0x0000, 0x0, 0x29b1, "123456789" });
    algorithms->insert("CRC-16-CDMA2000",     CrcParams { "CRC-16-CDMA2000", 16, false, false, 0x0, 0xc867, 0x0, 0xffff, 0x0, 0x0000, 0x0, 0x4c06, "123456789" });
    algorithms->insert("CRC-16-CMS",          CrcParams { "CRC-16-CMS", 16, false, false, 0x0, 0x8005, 0x0, 0xffff, 0x0, 0x0000, 0x0, 0xaee7, "123456789" });
    algorithms->insert("CRC-16-CRC-A",        CrcParams { "CRC-16-CRC-A", 16, true, true, 0x0, 0x1021, 0x0, 0xc6c6, 0x0, 0x0000, 0x0, 0xbf05, "123456789" });
    algorithms->insert("CRC-16-DDS-110",      CrcParams { "CRC-16-DDS-110", 16, false, false, 0x0, 0x8005, 0x0, 0x800d, 0x0, 0x0000, 0x0, 0x9ecf, "123456789" });
    algorithms->insert("CRC-16-DECT-R",       CrcParams { "CRC-16-DECT-R", 16, false, false, 0x0, 0x0589, 0x0, 0x0000, 0x0, 0x0001, 0x0, 0x007e, "123456789" });
    algorithms->insert("CRC-16-DECT-X",       CrcParams { "CRC-16-DECT-X", 16, false, false, 0x0, 0x0589, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x007f, "123456789" });
    algorithms->insert("CRC-16-DNP",          CrcParams { "CRC-16-DNP", 16, true, true, 0x0, 0x3d65, 0x0, 0x0000, 0x0, 0xffff, 0x0, 0xea82, "123456789" });
    algorithms->insert("CRC-16-EN-13757",     CrcParams { "CRC-16-EN-13757", 16, false, false, 0x0, 0x3d65, 0x0, 0x0000, 0x0, 0xffff, 0x0, 0xc2b7, "123456789" });
    algorithms->insert("CRC-16-GENIBUS",      CrcParams { "CRC-16-GENIBUS", 16, false, false, 0x0, 0x1021, 0x0, 0xffff, 0x0, 0xffff, 0x0, 0xd64e, "123456789" });
    algorithms->insert("CRC-16-GSM",          CrcParams { "CRC-16-GSM", 16, false, false, 0x0, 0x1021, 0x0, 0x0000, 0x0, 0xffff, 0x0, 0xce3c, "123456789" });
    algorithms->insert("CRC-16-KERMIT",       CrcParams { "CRC-16-KERMIT", 16, true, true, 0x0, 0x1021, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x2189, "123456789" });
    algorithms->insert("CRC-16-LJ1200",       CrcParams { "CRC-16-LJ1200", 16, false, false, 0x0, 0x6f63, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0xbdf4, "123456789" });
    algorithms->insert("CRC-16-MAXIM",        CrcParams { "CRC-16-MAXIM", 16, true, true, 0x0, 0x8005, 0x0, 0x0000, 0x0, 0xffff, 0x0, 0x44c2, "123456789" });
    algorithms->insert("CRC-16-MCRF4XX",      CrcParams { "CRC-16-MCRF4XX", 16, true, true, 0x0, 0x1021, 0x0, 0xffff, 0x0, 0x0000, 0x0, 0x6f91, "123456789" });
    algorithms->insert("CRC-16-MODBUS",       CrcParams { "CRC-16-MODBUS", 16, true, true, 0x0, 0x8005, 0x0, 0xffff, 0x0, 0x0000, 0x0, 0x4b37, "123456789" });
    algorithms->insert("CRC-16-OPENSAFETY-A", CrcParams { "CRC-16-OPENSAFETY-A", 16, false, false, 0x0, 0x5935, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x5d38, "123456789" });
    algorithms->insert("CRC-16-OPENSAFETY-B", CrcParams { "CRC-16-OPENSAFETY-B", 16, false, false, 0x0, 0x755b, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x20fe, "123456789" });
    algorithms->insert("CRC-16-PROFIBUS",     CrcParams { "CRC-16-PROFIBUS", 16, false, false, 0x0, 0x1dcf, 0x0, 0xffff, 0x0, 0xffff, 0x0, 0xa819, "123456789" });
    algorithms->insert("CRC-16-RIELLO",       CrcParams { "CRC-16-RIELLO", 16, true, true, 0x0, 0x1021, 0x0, 0xb2aa, 0x0, 0x0000, 0x0, 0x63d0, "123456789" });
    algorithms->insert("CRC-16-T10-DIF",      CrcParams { "CRC-16-T10-DIF", 16, false, false, 0x0, 0x8bb7, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0xd0db, "123456789" });
    algorithms->insert("CRC-16-TELEDISK",     CrcParams { "CRC-16-TELEDISK", 16, false, false, 0x0, 0xa097, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x0fb3, "123456789" });
    algorithms->insert("CRC-16-TMS37157",     CrcParams { "CRC-16-TMS37157", 16, true, true, 0x0, 0x1021, 0x0, 0x89ec, 0x0, 0x0000, 0x0, 0x26b1, "123456789" });
    algorithms->insert("CRC-16-USB",          CrcParams { "CRC-16-USB", 16, true, true, 0x0, 0x8005, 0x0, 0xffff, 0x0, 0xffff, 0x0, 0xb4c8, "123456789" });
    algorithms->insert("CRC-16-X-25",         CrcParams { "CRC-16-X-25", 16, true, true, 0x0, 0x1021, 0x0, 0xffff, 0x0, 0xffff, 0x0, 0x906e, "123456789" });
    algorithms->insert("CRC-16-XMODEM",       CrcParams { "CRC-16-XMODEM", 16, false, false, 0x0, 0x1021, 0x0, 0x0000, 0x0, 0x0000, 0x0, 0x31c3, "123456789" });
    algorithms->insert("CRC-17-CAN-FD",       CrcParams { "CRC-17-CAN-FD", 17, false, false, 0x0, 0x1685b, 0x0, 0x00000, 0x0, 0x00000, 0x0, 0x04f03, "123456789" });
    algorithms->insert("CRC-21-CAN-FD",       CrcParams { "CRC-21-CAN-FD", 21, false, false, 0x0, 0x102899, 0x0, 0x000000, 0x0, 0x000000, 0x0, 0x0ed841, "123456789" });
    algorithms->insert("CRC-24",              CrcParams { "CRC-24", 24, false, false, 0x0, 0x864cfb, 0x0, 0xb704ce, 0x0, 0x000000, 0x0, 0x21cf02, "123456789" });
    algorithms->insert("CRC-24-BLE",          CrcParams { "CRC-24-BLE", 24, true, true, 0x0, 0x00065b, 0x0, 0x555555, 0x0, 0x000000, 0x0, 0xc25a56, "123456789" });
    algorithms->insert("CRC-24-FLEXRAY-A",    CrcParams { "CRC-24-FLEXRAY-A", 24, false, false, 0x0, 0x5d6dcb, 0x0, 0xfedcba, 0x0, 0x000000, 0x0, 0x7979bd, "123456789" });
    algorithms->insert("CRC-24-FLEXRAY-B",    CrcParams { "CRC-24-FLEXRAY-B", 24, false, false, 0x0, 0x5d6dcb, 0x0, 0xabcdef, 0x0, 0x000000, 0x0, 0x1f23b8, "123456789" });
    algorithms->insert("CRC-24-INTERLAKEN",   CrcParams { "CRC-24-INTERLAKEN", 24, false, false, 0x0, 0x328b63, 0x0, 0xffffff, 0x0, 0xffffff, 0x0, 0xb4f3e6, "123456789" });
    algorithms->insert("CRC-24-LTE-A",        CrcParams { "CRC-24-LTE-A", 24, false, false, 0x0, 0x864cfb, 0x0, 0x000000, 0x0, 0x000000, 0x0, 0xcde703, "123456789" });
    algorithms->insert("CRC-24-LTE-B",        CrcParams { "CRC-24-LTE-B", 24, false, false, 0x0, 0x800063, 0x0, 0x000000, 0x0, 0x000000, 0x0, 0x23ef52, "123456789" });
    algorithms->insert("CRC-30-CDMA",         CrcParams { "CRC-30-CDMA", 30, false, false, 0x0, 0x2030b9c7, 0x0, 0x3fffffff, 0x0, 0x3fffffff, 0x0, 0x04c34abf, "123456789" });
    algorithms->insert("CRC-31-PHILIPS",      CrcParams { "CRC-31-PHILIPS", 31, false, false, 0x0, 0x04c11db7, 0x0, 0x7fffffff, 0x0, 0x7fffffff, 0x0, 0x0ce9e46c, "123456789" });
    algorithms->insert("CRC-32",              CrcParams { "CRC-32", 32, true, true, 0x0, 0x04c11db7, 0x0, 0xffffffff, 0x0, 0xffffffff, 0x0, 0xcbf43926, "123456789" });
    algorithms->insert("CRC-32-AUTOSAR",      CrcParams { "CRC-32-AUTOSAR", 32, true, true, 0x0, 0xf4acfb13, 0x0, 0xffffffff, 0x0, 0xffffffff, 0x0, 0x1697d06a, "123456789" });
    algorithms->insert("CRC-32-BZIP2",        CrcParams { "CRC-32-BZIP2", 32, false, false, 0x0, 0x04c11db7, 0x0, 0xffffffff, 0x0, 0xffffffff, 0x0, 0xfc891918, "123456789" });
    algorithms->insert("CRC-32-JAMCRC",       CrcParams { "CRC-32-JAMCRC", 32, true, true, 0x0, 0x04c11db7, 0x0, 0xffffffff, 0x0, 0x00000000, 0x0, 0x340bc6d9, "123456789" });
    algorithms->insert("CRC-32-MPEG-2",       CrcParams { "CRC-32-MPEG-2", 32, false, false, 0x0, 0x04c11db7, 0x0, 0xffffffff, 0x0, 0x00000000, 0x0, 0x0376e6e7, "123456789" });
    algorithms->insert("CRC-32-POSIX",        CrcParams { "CRC-32-POSIX", 32, false, false, 0x0, 0x04c11db7, 0x0, 0x00000000, 0x0, 0xffffffff, 0x0, 0x765e7680, "123456789" });
    algorithms->insert("CRC-32-XFER",         CrcParams { "CRC-32-XFER", 32, false, false, 0x0, 0x000000af, 0x0, 0x00000000, 0x0, 0x00000000, 0x0, 0xbd0be338, "123456789" });
    algorithms->insert("CRC-32C",             CrcParams { "CRC-32C", 32, true, true, 0x0, 0x1edc6f41, 0x0, 0xffffffff, 0x0, 0xffffffff, 0x0, 0xe3069283, "123456789" });
    algorithms->insert("CRC-32D",             CrcParams { "CRC-32D", 32, true, true, 0x0, 0xa833982b, 0x0, 0xffffffff, 0x0, 0xffffffff, 0x0, 0x87315576, "123456789" });
    algorithms->insert("CRC-32Q",             CrcParams { "CRC-32Q", 32, false, false, 0x0, 0x814141ab, 0x0, 0x00000000, 0x0, 0x00000000, 0x0, 0x3010bf7f, "123456789" });
    algorithms->insert("CRC-40-GSM",          CrcParams { "CRC-40-GSM", 40, false, false, 0x0, 0x0004820009, 0x0, 0x0000000000, 0x0, 0xffffffffff, 0x0, 0xd4164fc646, "123456789" });
    algorithms->insert("CRC-64",              CrcParams { "CRC-64", 64, false, false, 0x0, 0x42f0e1eba9ea3693, 0x0, 0x0000000000000000, 0x0, 0x0000000000000000, 0x0, 0x6c40df5f0b497347, "123456789" });
    algorithms->insert("CRC-64-GO-ISO",       CrcParams { "CRC-64-GO-ISO", 64, true, true, 0x0, 0x000000000000001b, 0x0, 0xffffffffffffffff, 0x0, 0xffffffffffffffff, 0x0, 0xb90956c775a41001, "123456789" });
    algorithms->insert("CRC-64-WE",           CrcParams { "CRC-64-WE", 64, false, false, 0x0, 0x42f0e1eba9ea3693, 0x0, 0xffffffffffffffff, 0x0, 0xffffffffffffffff, 0x0, 0x62ec59e3f1a4f00a, "123456789" });
    algorithms->insert("CRC-64-XZ",           CrcParams { "CRC-64-XZ", 64, true, true, 0x0, 0x42f0e1eba9ea3693, 0x0, 0xffffffffffffffff, 0x0, 0xffffffffffffffff, 0x0, 0x995dc9bbdf1939fa, "123456789" });
    algorithms->insert("CRC-82-DARC",         CrcParams { "CRC-82-DARC", 82, true, true, 0x0308c, 0x0111011401440411, 0x00000, 0x0000000000000000, 0x00000, 0x0000000000000000, 0x09ea8, 0x3f625023801fd612, "123456789" });
/*INDENT_ENABLE*/
}
}

/*INDENT_DISABLE*/
Q_DECLARE_METATYPE(boost::multiprecision::uint128_t)
Q_DECLARE_METATYPE(std::size_t)
Q_DECLARE_METATYPE(Qt::HANDLE)
Q_DECLARE_METATYPE(model_t)
/*INDENT_ENABLE*/


int
main(int argc, char *argv[])
{
  QApplication application(argc, argv);

  QCoreApplication::setOrganizationName(PRODUCT_COMPANY_NAME_SHORT);
  QCoreApplication::setOrganizationDomain(PRODUCT_COMPANY_DOMAIN);
  QCoreApplication::setApplicationName(PRODUCT_PRODUCT_NAME);
  QCoreApplication::setApplicationVersion(PRODUCT_VERSION_FULL_STR);
  QCoreApplication::setAttribute(Qt::AA_NativeWindows, true);
  QGuiApplication::setApplicationDisplayName(PRODUCT_PRODUCT_NAME);

  qRegisterMetaType<boost::multiprecision::uint128_t>("uint128_t");
  qRegisterMetaType<std::size_t>("std::size_t");
  qRegisterMetaType<Qt::HANDLE>("Qt::HANDLE");
  qRegisterMetaType<model_t>("model_t");


  /* read all xml files in current /models folder */
  std::shared_ptr<QMap<QString, CrcParams>> algorithms = std::make_shared<QMap<QString, CrcParams>>();
  initAllCrcAlgorithms(algorithms);
  // GUI application starts here...
  MainWindow mainwindow;

  mainwindow.updatePredefinedAlgorithms(algorithms);

  LOG_TRACE("mainwindow show ...");
  mainwindow.show();

  LOG_TRACE("start the application ...");
  return application.exec();
}
