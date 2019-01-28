#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "crccaltab.h"
#include "tooltips.h"
#include "stylesheet.h"
#include "settingkeys.h"
#include <QFileDialog>
#include <QMessageBox>

CalTab::CalTab()
{

}


CalTab::~CalTab()
{
}


quint64
CalTab::validateParams()
{
  return Q_UINT64_C(0);
}


void
MainWindow::on_crcCalcOpenFilePushButton_clicked()
{
  ui->crcInputFromFileRadioButton->setChecked(true);
  ui->crcContFmtBinaryBtn->setDisabled(false);
  ui->crcContFmtBinaryBtn->setChecked(true);
  ui->crcContFmtBinaryBtn->setCheckable(true);

  m_ctab.curr_file = QFileDialog::getOpenFileName(this, tr("Open a File"), m_ctab.base_dir);

  if (!m_ctab.curr_file.isEmpty())
  {
    m_ctab.base_dir = QFileInfo(m_ctab.curr_file).path();
    ui->crcInputFilePathLineEdit->setText(m_ctab.curr_file);
    ui->directInputPlainTextEdit->setEnabled(false);
  }
}


void
MainWindow::on_crcCalculatorToolButton_clicked()
{
  ui->stackedWidget->setCurrentIndex(0);
  ui->crcCalculatorToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->btnEncry->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->btnUtils->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_btnEncry_clicked()
{
  ui->stackedWidget->setCurrentIndex(1);
  ui->btnEncry->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->crcCalculatorToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->btnUtils->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_btnUtils_clicked()
{
  ui->stackedWidget->setCurrentIndex(2);
  ui->btnUtils->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->btnEncry->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->crcCalculatorToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::resizeEvent(QResizeEvent *event)
{
  QMainWindow::resizeEvent(event);
}


void
MainWindow::moveEvent(QMoveEvent *event)
{
  QMainWindow::moveEvent(event);

  // qDebug("x = %d, y = %d, width = %d, height = %d\n",
  // geometry().x(),
  // geometry().y(),
  // geometry().width(),
  // geometry().height());
}


void
MainWindow::rePosition()
{
  QDesktopWidget *desktop = QApplication::desktop();

  if (desktop)
  {
    QPoint np;
    QRect  rect = desktop->availableGeometry(this);

    if (rect.width() >= kDefaultMiniWidth)
    {
      np.setX(rect.x() + (rect.width() - kDefaultMiniWidth) / 2);
    }
    else
    {
      np.setX(rect.x());
    }

    if (rect.height() >= kDefaultMiniHeight)
    {
      np.setY(rect.y() + (rect.height() - kDefaultMiniHeight) / 2);
    }
    else
    {
      np.setY(rect.y());
    }

    move(np);
  }
}


void
MainWindow::writeSettings()
{
  g_appSettings.setValue(KEY_MAIN_WINDOW_SIZE, size());
  g_appSettings.setValue(KEY_MAIN_WINDOW_POS, pos());
  g_appSettings.setValue(KEY_MAIN_WINDOW_FULLSCREEN, isFullScreen());
}


void
MainWindow::readSettings()
{
  QPoint pos = g_appSettings.value(KEY_MAIN_WINDOW_POS).toPoint();

  (  (pos.x() == 0)
  && (pos.y() == 0)) ? rePosition() : move(pos);
  resize(g_appSettings.value(KEY_MAIN_WINDOW_SIZE, QSize(kDefaultMiniWidth, kDefaultMiniHeight)).toSize());
  g_appSettings.value(KEY_MAIN_WINDOW_FULLSCREEN, QVariant(0)).toBool() ? showFullScreen() : showNormal();
}


void
MainWindow::setupTooltips()
{
  ui->polyNormalRepRadioButton->setToolTip(TIPS_NORMAL_POLYNOMIMAL);
  ui->polyNormalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui->polyReversedRepRadioButton->setToolTip(TIPS_REVERSED_POLYNOMIAL);
  ui->polyReversedRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui->polyReciprocalRepRadioButton->setToolTip(TIPS_RECIPROCAL_POLYNOMIAL);
  ui->polyReciprocalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui->polyKoopmanRepRadioButton->setToolTip(TIPS_KOOPMAN_POLYNOMIAL);
  ui->polyKoopmanRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui->crcCalcExportToFilePushButton->setToolTip(tr("Export result to file"));
  ui->crcCalcExportToFilePushButton->setToolTipDuration(TIPS_DURATION_MS);
}


void
MainWindow::setupToolButtons()
{
  // setup the top selectors
  ui->crcCalculatorToolButton->setIconSize(QSize(64, 64));
  ui->btnEncry->setIconSize(QSize(64, 64));
  ui->btnUtils->setIconSize(QSize(64, 64));

  ui->crcCalculatorToolButton->setIcon(QIcon(":/image/crc_app_64.png"));
  ui->btnEncry->setIcon(QIcon(":/image/encry_app_64.png"));
  ui->btnUtils->setIcon(QIcon(":/image/utils_app_64.png"));

  ui->crcCalculatorToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->crcCalculatorToolButton->setText("CRC");
  ui->crcCalculatorToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui->btnEncry->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->btnEncry->setText("Encryption");
  ui->btnEncry->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui->btnUtils->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->btnUtils->setText("Utilities");
  ui->btnUtils->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
}


void
MainWindow::registerDataType()
{
  // register DataType for signal/slot use
  qRegisterMetaType<CcDataType>("DataType");
  qRegisterMetaType<CRCModel>("CRCModel");
  qRegisterMetaType<quint64>("quint64");
}
