#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <memory>
#include <algorithm>
#include <QWidget>
#include <QValidator>
#include <QRegExp>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFuture>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QEvent>


void
MainWindow::on_rFromFileBtn_toggled(bool checked)
{
  if (checked)
  {
    ui->rDirInputFld->setEnabled(false);
    ui->rOpnFileBtn->setEnabled(true);
    ui->rFromFileFld->setEnabled(true);
    ui->rBinaryBtn->setEnabled(true);
    ui->rBinaryBtn->setCheckable(true);
    ui->rBinaryBtn->setChecked(true);
    ui->rAsciiBtn->setEnabled(false);

    // if user checked the ascii/hex viewer, diable it now and restore to native text
    ui->rAsciiBtn->setChecked(false);
    ui->rAsciiHexBtn->setEnabled(false);

    ui->rAsciiBtn->setToolTip("Read file line by line, end-of-line characters will be ignored");
    ui->rAsciiBtn->setToolTipDuration(3000);
    ui->rBinaryBtn->setToolTip("Read file in binary mode");
    ui->rBinaryBtn->setToolTipDuration(3000);
    ui->rHexBtn->setToolTip("Hex string only, white spaces and non-hex string will be ignored");
    ui->rHexBtn->setToolTipDuration(3000);
    ui->rIgnoreWSBtn->setToolTip("Remove all white spaces");
    ui->rIgnoreWSBtn->setToolTipDuration(3000);
    ui->rAsciiHexBtn->setToolTip("Show both Ascii and Hex code");
    ui->rAsciiHexBtn->setToolTipDuration(3000);
  }
}


void
MainWindow::on_rDirInputBtn_toggled(bool checked)
{
  if (checked)
  {
    ui->rFromFileFld->setDisabled(true);
    ui->rOpnFileBtn->setDisabled(true);
    ui->rBinaryBtn->setDisabled(true);
    ui->rAsciiBtn->setChecked(true);
    ui->rAsciiHexBtn->setEnabled(true);
    ui->rDirInputFld->setEnabled(true);
    ui->rDirInputFld->setPlainText("123456789");
    ui->rAsciiBtn->setToolTip("Ascii text only, all other text will be converted to utf-8");
    ui->rAsciiBtn->setToolTipDuration(3000);

    ui->rHexBtn->setToolTip("Hex string only, white spaces will be ignored");
    ui->rHexBtn->setToolTipDuration(3000);

    ui->rBinaryBtn->setToolTip("Mode for input from file only");
    ui->rBinaryBtn->setToolTipDuration(3000);

    ui->rIgnoreWSBtn->setToolTip("Remove all white spaces");
    ui->rIgnoreWSBtn->setToolTipDuration(3000);

    ui->rAsciiHexBtn->setToolTip("Show both ascii and hex code");
    ui->rAsciiHexBtn->setToolTipDuration(3000);
  }
}


void
MainWindow::on_rOpnFileBtn_clicked()
{
}


void
MainWindow::on_rAsciiBtn_toggled(bool checked)
{
  Q_UNUSED(checked);
}


void
MainWindow::on_rBinaryBtn_toggled(bool checked)
{
  Q_UNUSED(checked);
}


void
MainWindow::on_rHexBtn_toggled(bool checked)
{
  Q_UNUSED(checked);
}


void
MainWindow::on_rIgnoreWSBtn_toggled(bool checked)
{
  Q_UNUSED(checked);
}
