/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it under
 * the  terms  of the GNU General Public License as published by the Free Software
 * Foundation,  either  version  3  of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
 * PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#include "lookuptablewindow.h"
#include "ui_lookuptablewindow.h"
#include <QFileDialog>
#include <QMessageBox>

CrcLookupTableDialog::CrcLookupTableDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::LookupTableWindow)
{
  ui->setupUi(this);
  setAttribute(Qt::WA_DeleteOnClose, true);

  // m_clipboard = QApplication::clipboard();

  // set the textedit font as monotype font
  //ui->CRCLoopupTablePlainTextEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  //ui->CRCLookuptableButton->setChecked(true);
  //ui->CRCLoopupTablePlainTextEdit->setReadOnly(true);
  m_crclutStr.clear();
  m_rcrclutStr.clear();
}


CrcLookupTableDialog::~CrcLookupTableDialog()
{
  delete ui;
}


void
CrcLookupTableDialog::updateCRCModelInfor(const CrcParams &crcmodel)
{
  ui->CRCWidthLableValue->setText(QString::number(crcmodel.width, 10));
  ui->CRCPolynomLabelValue->setText(QString("0x") + QString::number(crcmodel.poly, 16).toUpper());
  ui->CRCInitValueLabelValue->setText(QString("0x") + QString::number(crcmodel.init, 16).toUpper());
  ui->CRCFinalXORValueLabelValue->setText(QString("0x") + QString::number(crcmodel.xorout, 16).toUpper());
  ui->CRCNameLabel->setText(crcmodel.name);
  ui->CRCCheckLabel->setText(QString("0x") + QString::number(crcmodel.check, 16).toUpper());

  if (crcmodel.refout)
  {
    ui->CRCReflectOutputLabelValue->setText("True");
  }
  else
  {
    ui->CRCReflectOutputLabelValue->setText("False");
  }

  if (crcmodel.refin)
  {
    ui->CRCReflectInputLabelValue->setText("True");
    ui->crcSlicingBy8LookupTableRadioButton->setChecked(true);
  }
  else
  {
    ui->CRCReflectInputLabelValue->setText("False");
    ui->CRCLookuptableButton->setChecked(true);
  }
}


void
CrcLookupTableDialog::updateLutStr(const QString &lutstr, const QString &rlutstr)
{
  m_crclutStr  = lutstr;
  m_rcrclutStr = rlutstr;

  if (ui->CRCLookuptableButton->isChecked())
  {
    ui->CRCLoopupTablePlainTextEdit->setPlainText(m_crclutStr);
  }
  else
  {
    ui->CRCLoopupTablePlainTextEdit->setPlainText(m_rcrclutStr);
  }

  ui->CRCLoopupTablePlainTextEdit->repaint();
}


void
CrcLookupTableDialog::on_CRCLookuptableButton_toggled(bool checked)
{
  if (checked)
  {
    ui->CRCLoopupTablePlainTextEdit->setPlainText(m_crclutStr);
  }

  ui->CRCLoopupTablePlainTextEdit->repaint();
}


void
CrcLookupTableDialog::on_crcSlicingBy8LookupTableRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui->CRCLoopupTablePlainTextEdit->setPlainText(m_rcrclutStr);
  }

  ui->CRCLoopupTablePlainTextEdit->repaint();
}


void
CrcLookupTableDialog::on_LookupTableCopyButton_clicked()
{
  QClipboard *clipboard = QApplication::clipboard();

  if (clipboard)
  {
    clipboard->setText(ui->CRCLoopupTablePlainTextEdit->toPlainText());
  }
}


void
CrcLookupTableDialog::on_CRCLookupTableExportButton_clicked(bool checked)
{
  (void)checked;
  QString filename = QFileDialog::getSaveFileName(
    dynamic_cast<QWidget *>(this),
    tr("Save CRC Lookup Table As"),
    "lookuptable.txt",
    tr("Text files (*.txt);;All files (*.*)"));

  if (  filename.isEmpty()
     || filename.isNull())
  {
    return;
  }
  else
  {
    QFile file(filename);

    if (!file.open(QIODevice::WriteOnly))
    {
      QMessageBox::information(dynamic_cast<QWidget *>(this), tr("Unable to open file"), file.errorString());
      return;
    }

    file.write(ui->CRCLoopupTablePlainTextEdit->toPlainText().toUtf8());
    file.close();
  }
}
