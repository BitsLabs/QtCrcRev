/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it under
 * the  terms  of the GNU General Public License as published by the Free Software
 * Foundation,  either  version  3  of the License, or (at your option) any
 * later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
 * PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#ifndef LOOKUPTABLEWINDOW_H
#define LOOKUPTABLEWINDOW_H
#include <QtGlobal>
#include <QDialog>


#include "crcsolver.h"
#include  <QClipboard>

namespace Ui {
class LookupTableWindow;
}

class CrcLookupTableDialog : public QDialog
{
  Q_OBJECT
public:
  explicit CrcLookupTableDialog(QWidget *parent = 0);
  ~CrcLookupTableDialog();
  void updateCRCModelInfor(const CrcParams &crcmodel);
  void refresh();
  void updateLutStr(const QString &lutstr, const QString &rlutstr);

private slots:
  void on_CRCLookuptableButton_toggled(bool checked);
  void on_crcSlicingBy8LookupTableRadioButton_toggled(bool checked);
  void on_LookupTableCopyButton_clicked();
  void on_CRCLookupTableExportButton_clicked(bool checked);

private:
  Ui::LookupTableWindow *ui;
  CrcParams  m_crcModel;
  QString    m_crclutStr;
  QString    m_rcrclutStr;
  //QClipboard *m_clipboard;
};


#endif /* LOOKUPTABLEWINDOW_H */
