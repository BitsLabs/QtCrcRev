#ifndef CRC_CALTAB_H
#define CRC_CALTAB_H

#include "crcsolver.h"
#include "utils.h"
#include "model.h"
#include <QString>
#include <QMap>
#include <memory>

/**
 * @brief The CalTab class
 */
class CalTab
{
public:
  CalTab();
  ~CalTab();
  DISALLOW_COPY_AND_ASSIGN(CalTab);
  quint64 validateParams();

public:
  std::shared_ptr<QMap<QString, CRCModel> > models_map;
  ///< used to sort all the models by width, since map does not support sorting by values..:(
  std::vector<CRCModel> models;
  CRCModel   model;
  quint64    normal_poly;
  quint64    normal_poly_hi;
  quint64    reversed_poly;
  quint64    reversed_poly_hi;
  quint64    reciprocal_poly;
  quint64    reciprocal_poly_hi;
  quint64    koopman_poly;
  quint64    koopman_poly_hi;
  quint64    direct_init;
  quint64    direct_init_hi;
  quint64    nondirect_init;
  quint64    nondirect_init_hi;
  QString    base_dir;
  QString    curr_file;
  QString    raw_string;
  QByteArray formated_bytes;
  QString    nows_string;
  CcDataType data_type;
  bool       ignore_ws;
  bool       hex_ascii_view;
  bool       remove_bom;
  std::shared_ptr<QMap<QString, model_t> > m_modelsMap;  ///< Placeholder to hold all the models.
  std::vector<model_t> m_models;  ///< Another place holder to sort.
  model_t    m_model;             ///< Final CRC model used to calculate the CRC value for input string.
  QString    m_name;              ///< The name given to the CRC algorithm.
  quint16    m_width;             ///< The width of the algorithm expressed in bits.This is one less than the width of the Poly
  QByteArray m_poly;              ///< This is a binary value that should be specified as a hexadecimal number. The top bit of the poly should be omitted
  PolyRepr   m_polyRepr;          ///< Which representation the \p m_poly is using
  QByteArray m_polyNormal;        ///< \p m_poly vaule in normal representation
  QByteArray m_polyReversed;      ///< \p m_poly vaule in reversed representation
  QByteArray m_polyReciprocal;    ///< \p m_poly vaule in reciprocal representation
  QByteArray m_polyKoopman;       ///< \p m_poly vaule in reversed reciprocal representation
  QByteArray m_init;              ///< The initial value of the register
  bool       m_initIsDirect;      ///< \p m_init value is for direct or nodirect algorithm
  QByteArray m_initDir;           ///< \p m_init value for algorithms without augmented zero bits can be converted from one into another.
  QByteArray m_initNonDir;        ///< \p m_init value for algorithms with augmented zero bits can be converted from one into another.
  QByteArray m_xorout;            ///< The value used to XOR the final register value
  bool       m_refIn;             ///< If input bytes need to be reflected before feeded into the register
  bool       m_refOut;            ///< If the final output needs to be reflected
  QByteArray m_check;             ///< The CRC value for string "123456789"
  QString    m_baseDir;           ///< The base directory for the input file
  QString    m_currFile;          ///< The name of current input file
  QString    m_rawString;         ///< The raw string from the input textbox
  QByteArray m_formatedBytes;     ///< The formatted bytes,which is ready to use for calculation
  QString    m_noWSString;        ///< The string without any white spaces
  CcDataType m_dataType;          ///< The data type of input textbox or file
  bool       m_ignoreWS;          ///< If the white spaces in the input data should be ignored if the data is plain text
  bool       m_hexASCII;          ///< Convert the text into Hex mode or plain text mode
  bool       m_removeBOM;         ///< How to handle the BOM data in text file
}; // class CalTab


#endif // ifndef CRC_CALTAB_H
