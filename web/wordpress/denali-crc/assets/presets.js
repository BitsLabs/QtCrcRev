// Generated from models/*.json by web/generate_presets.py.
'use strict';
var DenaliCrcPresets = Object.freeze({
  "CRC-3/GSM": {
    "width": 3,
    "poly": "3",
    "init": "0",
    "xorout": "7",
    "refin": false,
    "refout": false
  },
  "CRC-3/ROHC": {
    "width": 3,
    "poly": "3",
    "init": "7",
    "xorout": "0",
    "refin": true,
    "refout": true
  },
  "CRC-4/G-704": {
    "width": 4,
    "poly": "3",
    "init": "0",
    "xorout": "0",
    "refin": true,
    "refout": true
  },
  "CRC-4/INTERLAKEN": {
    "width": 4,
    "poly": "3",
    "init": "F",
    "xorout": "F",
    "refin": false,
    "refout": false
  },
  "CRC-5/EPC-C1G2": {
    "width": 5,
    "poly": "09",
    "init": "09",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-5/G-704": {
    "width": 5,
    "poly": "15",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-5/USB": {
    "width": 5,
    "poly": "05",
    "init": "1F",
    "xorout": "1F",
    "refin": true,
    "refout": true
  },
  "CRC-6/CDMA2000-A": {
    "width": 6,
    "poly": "27",
    "init": "3F",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-6/CDMA2000-B": {
    "width": 6,
    "poly": "07",
    "init": "3F",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-6/DARC": {
    "width": 6,
    "poly": "19",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-6/G-704": {
    "width": 6,
    "poly": "03",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-6/GSM": {
    "width": 6,
    "poly": "2F",
    "init": "00",
    "xorout": "3F",
    "refin": false,
    "refout": false
  },
  "CRC-7/MMC": {
    "width": 7,
    "poly": "09",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-7/ROHC": {
    "width": 7,
    "poly": "4F",
    "init": "7F",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-7/UMTS": {
    "width": 7,
    "poly": "45",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/AUTOSAR": {
    "width": 8,
    "poly": "2F",
    "init": "FF",
    "xorout": "FF",
    "refin": false,
    "refout": false
  },
  "CRC-8/BLUETOOTH": {
    "width": 8,
    "poly": "A7",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-8/CDMA2000": {
    "width": 8,
    "poly": "9B",
    "init": "FF",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/DARC": {
    "width": 8,
    "poly": "39",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-8/DVB-S2": {
    "width": 8,
    "poly": "D5",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/GSM-A": {
    "width": 8,
    "poly": "1D",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/GSM-B": {
    "width": 8,
    "poly": "49",
    "init": "00",
    "xorout": "FF",
    "refin": false,
    "refout": false
  },
  "CRC-8/HITAG": {
    "width": 8,
    "poly": "1D",
    "init": "FF",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/I-432-1": {
    "width": 8,
    "poly": "07",
    "init": "00",
    "xorout": "55",
    "refin": false,
    "refout": false
  },
  "CRC-8/I-CODE": {
    "width": 8,
    "poly": "1D",
    "init": "FD",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/LTE": {
    "width": 8,
    "poly": "9B",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/MAXIM-DOW": {
    "width": 8,
    "poly": "31",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-8/MIFARE-MAD": {
    "width": 8,
    "poly": "1D",
    "init": "C7",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/NRSC-5": {
    "width": 8,
    "poly": "31",
    "init": "FF",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/OPENSAFETY": {
    "width": 8,
    "poly": "2F",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/ROHC": {
    "width": 8,
    "poly": "07",
    "init": "FF",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-8/SAE-J1850": {
    "width": 8,
    "poly": "1D",
    "init": "FF",
    "xorout": "FF",
    "refin": false,
    "refout": false
  },
  "CRC-8/SMBUS": {
    "width": 8,
    "poly": "07",
    "init": "00",
    "xorout": "00",
    "refin": false,
    "refout": false
  },
  "CRC-8/TECH-3250": {
    "width": 8,
    "poly": "1D",
    "init": "FF",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-8/WCDMA": {
    "width": 8,
    "poly": "9B",
    "init": "00",
    "xorout": "00",
    "refin": true,
    "refout": true
  },
  "CRC-10/ATM": {
    "width": 10,
    "poly": "233",
    "init": "000",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-10/CDMA2000": {
    "width": 10,
    "poly": "3D9",
    "init": "3FF",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-10/GSM": {
    "width": 10,
    "poly": "175",
    "init": "000",
    "xorout": "3FF",
    "refin": false,
    "refout": false
  },
  "CRC-11/FLEXRAY": {
    "width": 11,
    "poly": "385",
    "init": "01A",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-11/UMTS": {
    "width": 11,
    "poly": "307",
    "init": "000",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-12/CDMA2000": {
    "width": 12,
    "poly": "F13",
    "init": "FFF",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-12/DECT": {
    "width": 12,
    "poly": "80F",
    "init": "000",
    "xorout": "000",
    "refin": false,
    "refout": false
  },
  "CRC-12/GSM": {
    "width": 12,
    "poly": "D31",
    "init": "000",
    "xorout": "FFF",
    "refin": false,
    "refout": false
  },
  "CRC-12/UMTS": {
    "width": 12,
    "poly": "80F",
    "init": "000",
    "xorout": "000",
    "refin": false,
    "refout": true
  },
  "CRC-13/BBC": {
    "width": 13,
    "poly": "1CF5",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-14/DARC": {
    "width": 14,
    "poly": "0805",
    "init": "0000",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-14/GSM": {
    "width": 14,
    "poly": "202D",
    "init": "0000",
    "xorout": "3FFF",
    "refin": false,
    "refout": false
  },
  "CRC-15/CAN": {
    "width": 15,
    "poly": "4599",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-15/MPT1327": {
    "width": 15,
    "poly": "6815",
    "init": "0000",
    "xorout": "0001",
    "refin": false,
    "refout": false
  },
  "CRC-16/ARC": {
    "width": 16,
    "poly": "8005",
    "init": "0000",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/CDMA2000": {
    "width": 16,
    "poly": "C867",
    "init": "FFFF",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/CMS": {
    "width": 16,
    "poly": "8005",
    "init": "FFFF",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/DDS-110": {
    "width": 16,
    "poly": "8005",
    "init": "800D",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/DECT-R": {
    "width": 16,
    "poly": "0589",
    "init": "0000",
    "xorout": "0001",
    "refin": false,
    "refout": false
  },
  "CRC-16/DECT-X": {
    "width": 16,
    "poly": "0589",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/DNP": {
    "width": 16,
    "poly": "3D65",
    "init": "0000",
    "xorout": "FFFF",
    "refin": true,
    "refout": true
  },
  "CRC-16/EN-13757": {
    "width": 16,
    "poly": "3D65",
    "init": "0000",
    "xorout": "FFFF",
    "refin": false,
    "refout": false
  },
  "CRC-16/GENIBUS": {
    "width": 16,
    "poly": "1021",
    "init": "FFFF",
    "xorout": "FFFF",
    "refin": false,
    "refout": false
  },
  "CRC-16/GSM": {
    "width": 16,
    "poly": "1021",
    "init": "0000",
    "xorout": "FFFF",
    "refin": false,
    "refout": false
  },
  "CRC-16/IBM-3740": {
    "width": 16,
    "poly": "1021",
    "init": "FFFF",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/IBM-SDLC": {
    "width": 16,
    "poly": "1021",
    "init": "FFFF",
    "xorout": "FFFF",
    "refin": true,
    "refout": true
  },
  "CRC-16/ISO-IEC-14443-3-A": {
    "width": 16,
    "poly": "1021",
    "init": "C6C6",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/KERMIT": {
    "width": 16,
    "poly": "1021",
    "init": "0000",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/LJ1200": {
    "width": 16,
    "poly": "6F63",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/M17": {
    "width": 16,
    "poly": "5935",
    "init": "FFFF",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/MAXIM-DOW": {
    "width": 16,
    "poly": "8005",
    "init": "0000",
    "xorout": "FFFF",
    "refin": true,
    "refout": true
  },
  "CRC-16/MCRF4XX": {
    "width": 16,
    "poly": "1021",
    "init": "FFFF",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/MODBUS": {
    "width": 16,
    "poly": "8005",
    "init": "FFFF",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/NRSC-5": {
    "width": 16,
    "poly": "080B",
    "init": "FFFF",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/OPENSAFETY-A": {
    "width": 16,
    "poly": "5935",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/OPENSAFETY-B": {
    "width": 16,
    "poly": "755B",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/PROFIBUS": {
    "width": 16,
    "poly": "1DCF",
    "init": "FFFF",
    "xorout": "FFFF",
    "refin": false,
    "refout": false
  },
  "CRC-16/RIELLO": {
    "width": 16,
    "poly": "1021",
    "init": "B2AA",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/SPI-FUJITSU": {
    "width": 16,
    "poly": "1021",
    "init": "1D0F",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/T10-DIF": {
    "width": 16,
    "poly": "8BB7",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/TELEDISK": {
    "width": 16,
    "poly": "A097",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/TMS37157": {
    "width": 16,
    "poly": "1021",
    "init": "89EC",
    "xorout": "0000",
    "refin": true,
    "refout": true
  },
  "CRC-16/UMTS": {
    "width": 16,
    "poly": "8005",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-16/USB": {
    "width": 16,
    "poly": "8005",
    "init": "FFFF",
    "xorout": "FFFF",
    "refin": true,
    "refout": true
  },
  "CRC-16/XMODEM": {
    "width": 16,
    "poly": "1021",
    "init": "0000",
    "xorout": "0000",
    "refin": false,
    "refout": false
  },
  "CRC-17/CAN-FD": {
    "width": 17,
    "poly": "1685B",
    "init": "00000",
    "xorout": "00000",
    "refin": false,
    "refout": false
  },
  "CRC-21/CAN-FD": {
    "width": 21,
    "poly": "102899",
    "init": "000000",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/BLE": {
    "width": 24,
    "poly": "00065B",
    "init": "555555",
    "xorout": "000000",
    "refin": true,
    "refout": true
  },
  "CRC-24/FLEXRAY-A": {
    "width": 24,
    "poly": "5D6DCB",
    "init": "FEDCBA",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/FLEXRAY-B": {
    "width": 24,
    "poly": "5D6DCB",
    "init": "ABCDEF",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/INTERLAKEN": {
    "width": 24,
    "poly": "328B63",
    "init": "FFFFFF",
    "xorout": "FFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-24/LTE-A": {
    "width": 24,
    "poly": "864CFB",
    "init": "000000",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/LTE-B": {
    "width": 24,
    "poly": "800063",
    "init": "000000",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/OPENPGP": {
    "width": 24,
    "poly": "864CFB",
    "init": "B704CE",
    "xorout": "000000",
    "refin": false,
    "refout": false
  },
  "CRC-24/OS-9": {
    "width": 24,
    "poly": "800063",
    "init": "FFFFFF",
    "xorout": "FFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-30/CDMA": {
    "width": 30,
    "poly": "2030B9C7",
    "init": "3FFFFFFF",
    "xorout": "3FFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-31/PHILIPS": {
    "width": 31,
    "poly": "04C11DB7",
    "init": "7FFFFFFF",
    "xorout": "7FFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-32/AIXM": {
    "width": 32,
    "poly": "814141AB",
    "init": "00000000",
    "xorout": "00000000",
    "refin": false,
    "refout": false
  },
  "CRC-32/AUTOSAR": {
    "width": 32,
    "poly": "F4ACFB13",
    "init": "FFFFFFFF",
    "xorout": "FFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-32/BASE91-D": {
    "width": 32,
    "poly": "A833982B",
    "init": "FFFFFFFF",
    "xorout": "FFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-32/BZIP2": {
    "width": 32,
    "poly": "04C11DB7",
    "init": "FFFFFFFF",
    "xorout": "FFFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-32/CD-ROM-EDC": {
    "width": 32,
    "poly": "8001801B",
    "init": "00000000",
    "xorout": "00000000",
    "refin": true,
    "refout": true
  },
  "CRC-32/CKSUM": {
    "width": 32,
    "poly": "04C11DB7",
    "init": "00000000",
    "xorout": "FFFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-32/ISCSI": {
    "width": 32,
    "poly": "1EDC6F41",
    "init": "FFFFFFFF",
    "xorout": "FFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-32/ISO-HDLC": {
    "width": 32,
    "poly": "04C11DB7",
    "init": "FFFFFFFF",
    "xorout": "FFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-32/JAMCRC": {
    "width": 32,
    "poly": "04C11DB7",
    "init": "FFFFFFFF",
    "xorout": "00000000",
    "refin": true,
    "refout": true
  },
  "CRC-32/MEF": {
    "width": 32,
    "poly": "741B8CD7",
    "init": "FFFFFFFF",
    "xorout": "00000000",
    "refin": true,
    "refout": true
  },
  "CRC-32/MPEG-2": {
    "width": 32,
    "poly": "04C11DB7",
    "init": "FFFFFFFF",
    "xorout": "00000000",
    "refin": false,
    "refout": false
  },
  "CRC-32/XFER": {
    "width": 32,
    "poly": "000000AF",
    "init": "00000000",
    "xorout": "00000000",
    "refin": false,
    "refout": false
  },
  "CRC-40/GSM": {
    "width": 40,
    "poly": "0004820009",
    "init": "0000000000",
    "xorout": "FFFFFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-64/ECMA-182": {
    "width": 64,
    "poly": "42F0E1EBA9EA3693",
    "init": "0000000000000000",
    "xorout": "0000000000000000",
    "refin": false,
    "refout": false
  },
  "CRC-64/GO-ISO": {
    "width": 64,
    "poly": "000000000000001B",
    "init": "FFFFFFFFFFFFFFFF",
    "xorout": "FFFFFFFFFFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-64/MS": {
    "width": 64,
    "poly": "259C84CBA6426349",
    "init": "FFFFFFFFFFFFFFFF",
    "xorout": "0000000000000000",
    "refin": true,
    "refout": true
  },
  "CRC-64/WE": {
    "width": 64,
    "poly": "42F0E1EBA9EA3693",
    "init": "FFFFFFFFFFFFFFFF",
    "xorout": "FFFFFFFFFFFFFFFF",
    "refin": false,
    "refout": false
  },
  "CRC-64/XZ": {
    "width": 64,
    "poly": "42F0E1EBA9EA3693",
    "init": "FFFFFFFFFFFFFFFF",
    "xorout": "FFFFFFFFFFFFFFFF",
    "refin": true,
    "refout": true
  },
  "CRC-82/DARC": {
    "width": 82,
    "poly": "0308C0111011401440411",
    "init": "000000000000000000000",
    "xorout": "000000000000000000000",
    "refin": true,
    "refout": true
  }
});
