/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project CRC Calculator is free software:
 * you can redistribute it and/or modify it under the  terms  of the GNU General
 * Public License as published by the Free Software Foundation,  either  version
 * 3  of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <memory>
#include <cstdint>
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
#include <QDesktopWidget>
#include <QSizePolicy>
#include <QDesktopServices>

#include "settingkeys.h"
#include "version.h"
#include "stylesheet.h"
#include "tooltips.h"
#include "crc_utils.h"
#include "logger.h"
#include "constants.h"

// ----------------------------------------------------------------------------
// Global variable definitions (declared in header file with 'extern')
// ----------------------------------------------------------------------------
QSettings g_appSettings(PRODUCT_COMPANY_NAME_SHORT, PRODUCT_PRODUCT_NAME);
using uint128_t = boost::multiprecision::uint128_t;
namespace {
}


// -----------------------------------------------------------------------------
// class implementation
// -----------------------------------------------------------------------------
MainWindow::MainWindow(QWidget *parent)
  : QMainWindow(parent)
  , ui(new Ui::MainWindow)
  , m_crcIsCalculating(false)
  , m_crcFinderSolverState(CrcSolverState::kCRC_SOLVER_STATE_READY)
  , m_crcFinderShowResultsDialog(true)
{
  setWindowTitle(PRODUCT_PRODUCT_NAME);
  ui->setupUi(this);
  setMinimumSize(QSize(kDefaultMiniWidth, kDefaultMiniHeight));

  // obtain clipboard
  m_clipboard = QApplication::clipboard();

  // create progressBar gadgets
  // m_lookuptableWindow = new LookupTableWindow;
  // m_wipDialog         = new WorkInProgressDialog;

  // adjust the margions
#if 1
  ui->stackedWidget->layout()->setContentsMargins(6, 6, 6, 6);
  ui->topframe->layout()->setContentsMargins(2, 2, 2, 2);
  ui->crcCmdFrame->layout()->setContentsMargins(2, 2, 2, 2);
  ui->crcCalculatorTab->layout()->setContentsMargins(2, 2, 2, 2);
  ui->pageCRC->layout()->setContentsMargins(2, 2, 2, 2);
#endif
  // show the crc frame first
  ui->stackedWidget->setCurrentIndex(0);

  // enable the calculator as entrance tab
  ui->crcTabs->setCurrentIndex(0);
  ui->statusBar->showMessage(tr("Ready to calculate CRC"));

  // restore previous settings
  readSettings();

  // setup hex input filter
  ui->paramPolynomialValueLineEdit->setValidator(&constants::kHex128Validator);
  ui->paramInitValueLineEdit->setValidator(&constants::kHex128Validator);
  ui->paramXorOutValueLineEdit->setValidator(&constants::kHex128Validator);


  // set crc calculator default options
  ui->predefinedAlgorithmsRadioButton->setChecked(true);
  ui->polyNormalRepRadioButton->setChecked(true);
  ui->directInitRadioButton->setChecked(true);
  ui->crcDirectInputRadioButton->setChecked(true);

  // ui->crcContFmtAsciiBtn->setChecked(true);
  if (getCurrentDataTypeOption() == DataType::kDATATYPE_ASCII_ENCODED)
  {
    ui->directInputPlainTextEdit->setPlainText("123456789");
  }
  else if (getCurrentDataTypeOption() == DataType::kDATATYPE_HEX_ENCODED)
  {
    QByteArray ba = QByteArray("123456789");
    ui->directInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
  }

  // set the textedit font as monotype font
  ui->directInputPlainTextEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  // ui->crcResultFld->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  ui->algorithmsComboBox->clear();

  // set the crc result lineedit to be readonly.
  ui->crcResultFld->setReadOnly(true);

  registerDataType();
  setupTooltips();
  // createActions();
  // createMenus();
  setupToolButtons();

  // update supportted data types
  ui->crcInputDataTypeComboBox->clear();
  ui->crcInputDataTypeComboBox->addItem(constants::kDataTypeRegularEncodedDataStr);
  ui->crcInputDataTypeComboBox->addItem(constants::kDataTypeHexEncodedDataStr);

  // setup connections

  m_crcCalculatorSolver = new (std::nothrow) CrcSolver;

  if (m_crcCalculatorSolver)
  {
    connect(m_crcCalculatorSolver,
            &CrcSolver::openFileWriteFailed,
            this,
            &MainWindow::on_openFileWriteFailed,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::openFileReadFailed,
            this,
            &MainWindow::on_openFileReadFailed,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::crcCalculationDone,
            this,
            &MainWindow::on_crcCalculationDone,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::progressBarUpdated,
            this,
            &MainWindow::on_progressUpdated,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::crcDataUpdate,
            this,
            &MainWindow::on_updateDirectInputPlainTextEditContent,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::updateProcessedBytes,
            this,
            &MainWindow::on_updateBytesProcessed,
            Qt::UniqueConnection);
    connect(m_crcCalculatorSolver,
            &CrcSolver::memoryAllocationFailed,
            this,
            &MainWindow::on_memoryAllocationFailure,
            Qt::UniqueConnection);
    connect(this,
            &MainWindow::startCrcCalculation,
            m_crcCalculatorSolver,
            &CrcSolver::on_startCrcCalculation,
            Qt::UniqueConnection);
  }
  else
  {
    LOG_ERROR("Memory allocation failed for CrcSolver");
    QCoreApplication::exit(-1);
  }

  // install event filter
  ui->directInputPlainTextEdit->installEventFilter(this);
  ui->crcInputFilePathLineEdit->installEventFilter(this);


  // crc finder input filter
  ui->crcFinderPolyStartValueLineEdit->setValidator(&constants::kHex64Validator);
  ui->crcFinderPolyEndValueLineEdit->setValidator(&constants::kHex64Validator);
  ui->crcFinderInitValueLineEdit->setValidator(&constants::kHex64Validator);
  ui->crcFinderXorOutValueLineEdit->setValidator(&constants::kHex64Validator);

  ui->crcFinderSearchPolyRadioButton->setChecked(true);

  // create search threads
  int maxthreads = QThread::idealThreadCount();

  if (maxthreads < 4)
  {
    maxthreads = 4;
  }

  for (int i = 0; i < maxthreads * 2; i++)
  {
    QThread   *t      = new (std::nothrow) QThread;
    CrcSolver *solver = new (std::nothrow) CrcSolver;

    if (  t
       && solver)
    {
      m_crcFinderThreadsList.push_back(t);
      m_crcSearchSolverList.push_back(solver);
    }
    else
    {
      if (t)
      {
        delete t;
      }

      if (solver)
      {
        delete solver;
      }
    }
  }
}


MainWindow::~MainWindow()
{
  if (m_crcCalculatorSolver)
  {
    m_crcCalculatorSolver->disconnect();
    delete m_crcCalculatorSolver;
    m_crcCalculatorSolver = nullptr;
  }

  while (!m_crcFinderThreadsList.isEmpty())
  {
    QThread *t = m_crcFinderThreadsList.takeFirst();

    if (t)
    {
      if (t->isRunning())
      {
        t->requestInterruption();
        QThread::usleep(50);
        t->quit();
        t->wait();
      }
      else
      {
        // LOG_INFO("Thread %p is not running", t);
      }

      delete t;
    }
  }

  while (!m_crcSearchSolverList.isEmpty())
  {
    delete m_crcSearchSolverList.takeFirst();
  }

  if (m_hexDumpQByteArrayThread.isRunning())
  {
    m_hexDumpQByteArrayThread.terminate();
    m_hexDumpQByteArrayThread.wait();
  }

  if (m_formatInputDataThread.isRunning())
  {
    m_formatInputDataThread.terminate();
    m_formatInputDataThread.wait();
  }

  if (m_crcCalculateThread.isRunning())
  {
    m_crcCalculateThread.requestInterruption();
    QThread::usleep(50);
    m_crcCalculateThread.quit();
    m_crcCalculateThread.wait();
  }

  delete ui;
  // delete m_lookuptableWindow;
  // delete m_wipDialog;
}


void
MainWindow::changeEvent(QEvent *e)
{
  switch (e->type())
  {
    case QEvent::LanguageChange:
      ui->retranslateUi(this);
      break;

    default:
      break;
  }

  QMainWindow::changeEvent(e);
}


bool
MainWindow::updatePredefinedAlgorithms(const std::shared_ptr<QMap<QString, CrcParams>> &algorithsmmap)
{
  if (algorithsmmap == nullptr)
  {
    return false;
  }

  ui->algorithmsComboBox->clear();
  m_crc_calc_tab.setAlgorithmsMap(algorithsmmap);

  for (auto item : m_crc_calc_tab.getAlgorithms())
  {
    ui->algorithmsComboBox->addItem(item.name);
  }

  // reset all the fields
  on_crcResetPushButton_clicked();

  return true;
}


void
MainWindow::closeEvent(QCloseEvent *event)
{
  if (  m_crcIsCalculating
     || (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_PAUSED)
     || (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_WORKING))
  {
    QMessageBox::StandardButton resBtn =
      QMessageBox::question(this,
                            QCoreApplication::applicationName(),
                            tr("There are still some tasks are running, do you really want to exit?\n"),
                            QMessageBox::No | QMessageBox::Yes,
                            QMessageBox::No);

    if (resBtn != QMessageBox::Yes)
    {
      event->ignore();
      return;
    }
    else
    {
      m_crcFinderShowResultsDialog = false;

      for (int i = 0; i < m_crcFinderThreadsList.size(); i++)
      {
        QThread *t = m_crcFinderThreadsList[i];

        if (  t
           && t->isRunning())
        {
          t->requestInterruption();
        }

        CrcSolver *solver = m_crcSearchSolverList[i];

        if (solver)
        {
          solver->setState(CrcSolverState::kCRC_SOLVER_STATE_READY);
        }
      }

      QThread::currentThread()->msleep(500);
      writeSettings();
      event->accept();
    }
  }
  else
  {
    writeSettings();
    event->accept();
  }
}


bool
MainWindow::eventFilter(QObject *obj, QEvent *ev)
{
  if (obj == ui->directInputPlainTextEdit)
  {
    if (ev->type() == QEvent::FocusOut)
    {
      // do nothing currently
    }
    else if (ev->type() == QEvent::FocusIn)
    {
      // do nothing currently
    }
  }
  else if (obj == ui->crcInputFilePathLineEdit)
  {
    if (ev->type() == QEvent::FocusIn)
    {
      ui->crcInputFromFileRadioButton->setEnabled(true);
      ui->crcInputFromFileRadioButton->setChecked(true);
    }
  }

  return QMainWindow::eventFilter(obj, ev);
}


void
MainWindow::on_openFileReadFailed(const QString &filename, const QString &error, const QString &extra)
{
  QMessageBox::warning(this,
                       QCoreApplication::applicationName(),
                       QString(tr("Cannot open %1 for reading:\n%2\n%3")).arg(filename).arg(error).arg(extra));
}


void
MainWindow::on_openFileWriteFailed(const QString &filename, const QString &error, const QString &extra)
{
  QMessageBox::warning(this,
                       QCoreApplication::applicationName(),
                       QString(tr("Cannot open %1 for writting:\n%2\n%3")).arg(filename).arg(error).arg(extra));
}


void
MainWindow::on_testsignale()
{
  LOG_INFO("recv on_test signal");
}


void
MainWindow::on_updateDirectInputPlainTextEditContent(const QByteArray &data)
{
  m_crc_calc_tab.setInputData(QString(data), m_crc_calc_tab.getCurrentInputDataType());
  pushHexDumpQByteArrayOnThread(data);
  ui->hexViewCheckBox->setChecked(true);
  ui->directInputPlainTextEdit->setReadOnly(true);
}


void
MainWindow::on_updateBytesProcessed(quint64 processed, quint64 total)
{
  QString totalstr      = QString::number(total);
  QString processedstr  = QString("%1").arg(processed, totalstr.size(), 10, QChar(' '));
  double  percentage    = (double)processed / (double)total * 100;
  QString percentagestr = QString("%1%").arg(percentage, 5, 'f', 2, QChar(' '));
  QString text = "Processed " + processedstr + " bytes, total " +
                 QString::number(total, 10) + " bytes (" + percentagestr + ")";

  // statusBar()->showMessage(tr(text.toStdString().c_str()));
  ui->crcResultFld->setText(text);
}


void
MainWindow::on_memoryAllocationFailure(std::size_t requestsize)
{
  QString msg = "Failed to allocate " + QString::number(requestsize) + " bytes memory!";

  QMessageBox::information(this, QCoreApplication::applicationName(), tr(msg.toStdString().c_str()));
  QApplication::exit(-1);
}


void
MainWindow::on_updateStatusBarMessage(const QString &message, const int timeout)
{
  statusBar()->showMessage(message, timeout);
}


void
MainWindow::on_progressUpdated(const int progress)
{
  // m_progressBar->setValue(progress);
}


// TODO: here by default the file name will be passed to m_ctab,
// need fix this, to pass to current active tab


void
MainWindow::on_openFileMenu()
{
  QString fileName = QFileDialog::getOpenFileName(this);

  if (!fileName.isEmpty())
  {
    m_crc_calc_tab.setInputFileName(fileName);
    ui->crcInputFromFileRadioButton->setChecked(true);
    ui->crcInputFilePathLineEdit->setText(fileName);
    setCurrentFile(fileName);
  }
}


void
MainWindow::createActions()
{
  m_openAct = new QAction(tr("&Open file..."), this);
  m_openAct->setShortcuts(QKeySequence::Open);
  m_openAct->setStatusTip(tr("Open an existing file"));
  connect(m_openAct, &QAction::triggered, this, &MainWindow::on_openFileMenu);

  for (auto i = 0; i < kMAXRECENTFILES; ++i)
  {
    m_recentFileActs[i] = new QAction(this);
    m_recentFileActs[i]->setVisible(false);
    connect(m_recentFileActs[i], &QAction::triggered, this, &MainWindow::on_openRecentFileMenu);
  }

  m_exitAct = new QAction(tr("E&xit"), this);
  m_exitAct->setShortcuts(QKeySequence::Quit);
  m_exitAct->setStatusTip(tr("Exit the application"));
  connect(m_exitAct, &QAction::triggered, qApp, &QApplication::closeAllWindows);

  m_aboutAct = new QAction(tr("&About"), this);
  m_aboutAct->setStatusTip(tr("Show the application's copyright and other information"));
  connect(m_aboutAct, &QAction::triggered, this, &MainWindow::on_aboutMenu);
}


void
MainWindow::createMenus()
{
  m_fileMenu = menuBar()->addMenu(tr("&File"));
  m_fileMenu->addAction(m_openAct);
  m_separatorAct = m_fileMenu->addSeparator();

  for (auto i = 0; i < kMAXRECENTFILES; ++i)
  {
    m_fileMenu->addAction(m_recentFileActs[i]);
  }

  m_fileMenu->addSeparator();
  m_fileMenu->addAction(m_exitAct);
  updateRecentFileActions();

  menuBar()->addSeparator();
  m_helpMenu = menuBar()->addMenu(tr("&Help"));
  m_helpMenu->addAction(m_aboutAct);
}


void
MainWindow::setCurrentFile(const QString &filename)
{
  m_crc_calc_tab.setInputFileName(filename);
  setWindowFilePath(filename);

  QStringList files = g_appSettings.value(KEY_RECENT_FILES_LIST).toStringList();
  files.removeAll(filename);
  files.prepend(filename);

  while (files.size() > kMAXRECENTFILES)
  {
    files.removeLast();
  }

  g_appSettings.setValue(KEY_RECENT_FILES_LIST, files);

  // updateRecentFileActions();

  foreach(QWidget * widget, QApplication::topLevelWidgets())
  {
    MainWindow *mainWin = qobject_cast<MainWindow *>(widget);

    if (mainWin)
    {
      mainWin->updateRecentFileActions();
    }
  }
}


void
MainWindow::updateRecentFileActions()
{
  QStringList files = g_appSettings.value(KEY_RECENT_FILES_LIST).toStringList();
  int         numRecentFiles = qMin(files.size(), static_cast<int>(kMAXRECENTFILES));

  for (auto i = 0; i < numRecentFiles; ++i)
  {
    QString text = tr("&%1 %2").arg(i + 1).arg(strippedName(files[i]));
    m_recentFileActs[i]->setText(text);
    m_recentFileActs[i]->setData(files[i]);
    m_recentFileActs[i]->setVisible(true);
  }

  for (auto j = numRecentFiles; j < kMAXRECENTFILES; ++j)
  {
    m_recentFileActs[j]->setVisible(false);
  }

  m_separatorAct->setVisible(numRecentFiles > 0);
}


QString
MainWindow::strippedName(const QString &fullfilename)
{
  return QFileInfo(fullfilename).fileName();
}


// TODO fix the filename, it should be passed to active tab, not only ctab


void
MainWindow::on_openRecentFileMenu()
{
  QAction *action = qobject_cast<QAction *>(sender());

  if (action)
  {
    QString fileName = action->data().toString();

    if (!fileName.isEmpty())
    {
      m_crc_calc_tab.setInputFileName(fileName);
      ui->crcInputFromFileRadioButton->setChecked(true);
      ui->crcInputFilePathLineEdit->setText(fileName);
      setCurrentFile(fileName);
    }
  }
}


void
MainWindow::on_aboutMenu()
{
  QMessageBox::information(this, QCoreApplication::applicationName(), tr("CRC Calculator"));
}


void
MainWindow::on_crcCalcOpenFilePushButton_clicked()
{
  ui->crcInputFromFileRadioButton->setChecked(true);

  QString filename = QFileDialog::getOpenFileName(this, tr("Open a File"), m_crc_calc_tab.getInputFileDir());
  m_crc_calc_tab.setInputFileName(filename);

  if (!filename.isEmpty())
  {
    m_crc_calc_tab.setInputFileDir(QFileInfo(m_crc_calc_tab.getInputFileName()).path());
    ui->crcInputFilePathLineEdit->setText(filename);

    QString  mimetype   = getFileMimeType(filename);
    DataType datatype   = getCurrentDataTypeOption();
    bool     istextfile = mimetype.startsWith("text", Qt::CaseInsensitive);

    ui->directInputPlainTextEdit->clear();
    QByteArray ba = getFilePreviewContentBytes(filename, datatype, constants::kOneMegaBytes);

    if (!ba.size())
    {
      m_crc_calc_tab.setInputData("", DataType::kDATATYPE_UNKNOWN);
      return;
    }

    m_crc_calc_tab.setInputDataBytes(ba);
    m_crc_calc_tab.setInputDataTypeByType(datatype);

    if (datatype == DataType::kDATATYPE_ASCII_ENCODED)
    {
      if (istextfile)
      {
        ui->directInputPlainTextEdit->setPlainText(ba.toStdString().c_str());
        ui->hexViewCheckBox->setEnabled(true);
        ui->hexViewCheckBox->setChecked(false);
        ui->crcInputDataTypeComboBox->setEnabled(true);
      }
      else
      {
        pushHexDumpQByteArrayOnThread(ba);
        ui->hexViewCheckBox->setEnabled(true);
        ui->hexViewCheckBox->setChecked(true);
        ui->crcInputDataTypeComboBox->setEnabled(true);
      }
    }
    else
    {
      ui->directInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
      ui->crcInputDataTypeComboBox->setEnabled(true);
      ui->hexViewCheckBox->setChecked(false);
    }

    if (mimetype.isEmpty())
    {
      mimetype = "unknown";
    }

    QFileInfo fileinfo(filename);
    qint64    totalsize = fileinfo.size();
    QString   statusmsg =
      QString("File type: %1, size: %2 bytes, preview size: %3 bytes").arg(mimetype).arg(totalsize).arg(ba.size());
    statusBar()->showMessage(statusmsg, 0);
  }
}


void
MainWindow::on_crcToolButton_clicked()
{
  ui->stackedWidget->setCurrentIndex(0);
  ui->crcToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_hashToolButton_clicked()
{
  ui->stackedWidget->setCurrentIndex(1);
  ui->hashToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->crcToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_utilsToolButton_clicked()
{
  ui->stackedWidget->setCurrentIndex(2);
  ui->utilsToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->crcToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::resizeEvent(QResizeEvent *event)
{
  QMainWindow::resizeEvent(event);
  LOG_INFO("main window size [%d %d]", this->geometry().width(), this->geometry().height());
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
  ui->crcToolButton->setIconSize(QSize(64, 64));
  ui->hashToolButton->setIconSize(QSize(64, 64));
  ui->utilsToolButton->setIconSize(QSize(64, 64));

  ui->crcToolButton->setIcon(QIcon(":/image/crc_app_64.png"));
  ui->hashToolButton->setIcon(QIcon(":/image/encry_app_64.png"));
  ui->utilsToolButton->setIcon(QIcon(":/image/utils_app_64.png"));

  ui->crcToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui->crcToolButton->setText("CRC");
  ui->crcToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->hashToolButton->setText("Encryption");
  ui->hashToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui->utilsToolButton->setText("Utilities");
  ui->utilsToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
}


void
MainWindow::registerDataType()
{
  // register DataType for signal/slot use
  qRegisterMetaType<DataType>("DataType");
  qRegisterMetaType<CrcParams>("CRCParams");
  qRegisterMetaType<quint64>("quint64");
  qRegisterMetaType<QByteArray>("QByteArray");
}


void
MainWindow::crcCalcUpdateParamsGroupUI(const CrcParams &params) // TODO: do we need update all the parameters?
{
  QString text;

  text = QString::number(params.width);
  ui->paramWidthValueLineEdit->setText(text);

  text = utils::uint128ToHexString(utils::compose128(params.poly_h, params.poly), params.width);
  ui->paramPolynomialValueLineEdit->setText(text);
  ui->polyNormalRepRadioButton->setChecked(true);

  text = utils::uint128ToHexString(utils::compose128(params.init_h, params.init), params.width);
  ui->paramInitValueLineEdit->setText(text);
  ui->directInitRadioButton->setChecked(true);

  text = utils::uint128ToHexString(utils::compose128(params.xorout_h, params.xorout), params.width);
  ui->paramXorOutValueLineEdit->setText(text);

  text = utils::uint128ToHexString(utils::compose128(params.check_h, params.check), params.width);
  ui->paramCheckValueLineEdit->setText(text);

  if (params.refin)
  {
    ui->paramRefinCheckBox->setChecked(Qt::CheckState::Checked);
  }
  else
  {
    ui->paramRefinCheckBox->setCheckState(Qt::CheckState::Unchecked);
  }

  if (params.refout)
  {
    ui->paramRefoutCheckBox->setChecked(Qt::CheckState::Checked);
  }
  else
  {
    ui->paramRefoutCheckBox->setChecked(Qt::CheckState::Unchecked);
  }
}


void
MainWindow::polyReprentationRadioButtonClicked(const CrcPolyRepr &rep)
{
  QString     activepoly;
  CrcPolyRepr activerep;

  m_crc_calc_tab.getActiveParamPolyString(activepoly, activerep);
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  if (activerep != rep)
  {
    // validate width value first
    QString widthstr = ui->paramWidthValueLineEdit->text();
    status = m_crc_calc_tab.setParamWidthString(widthstr);

    if (status != ErrorCode::kERROR_NO_ERROR)
    {
      // INDENT_DISABLE
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC width input '%1' is invalid:\n%2"))
                                  .arg(widthstr)
                                  .arg(ErrorCodeString(status)));
      // INDENT_ENABLE
      ui->paramWidthValueLineEdit->setFocus();
      return;
    }

    QString polystr = ui->paramPolynomialValueLineEdit->text().trimmed();

    if (polystr.isEmpty())
    {
      m_crc_calc_tab.setActivePolyRep(rep);
      return;
    }

    status = m_crc_calc_tab.setParamPolyString(polystr, activerep);

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
      QString txt = m_crc_calc_tab.getParamPolyString(rep);
      ui->paramPolynomialValueLineEdit->setText(txt);
      m_crc_calc_tab.setActivePolyRep(rep);
      m_crc_calc_tab.setActivePolyStr(txt);
      m_crc_calc_tab.setParamPolyString(txt, rep);
    }
    else
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            tr("CRC polynomial input '%1' is invalid:\n%2").arg(polystr).arg(ErrorCodeString(status)));
      ui->paramPolynomialValueLineEdit->setFocus();
      setPolyRepRadioButtonChecked(m_crc_calc_tab.getActivePolyRep());
    }
  }
}


void
MainWindow::on_crcResetPushButton_clicked()
{
  if (m_crc_calc_tab.getAlgorithms().size() > 0)
  {   /* update the crc parameter field based on the first one */
    m_crc_calc_tab.setAlgorithmParameters(m_crc_calc_tab.getAlgorithms()[0]);

    // set to use predefined crc models
    ui->predefinedAlgorithmsRadioButton->setChecked(true);
    ui->algorithmsComboBox->setCurrentIndex(0);
    crcCalcUpdateParamsGroupUI(m_crc_calc_tab.getAlgorithmParameters());
  }
  else
  {
    ui->customAlgorithmRadioButton->setChecked(true);
    // *INDENT_DISABLE*
    CrcParams t =
    {
      "CRC-32/MPEG-2",
      32,
      false,
      false,
      0x0,
      0x04c11db7,
      0x0,
      0xffffffff,
      0x0,
      0x00000000,
      0x0,
      0x0376e6e7,
      "123456789"
    };
    // *INDENT_ENABLE*
    crcCalcUpdateParamsGroupUI(t);
  }

  ui->crcDirectInputRadioButton->setChecked(true);
  ui->crcInputFilePathLineEdit->clear();
  ui->crcResultFld->clear();
  ui->directInputPlainTextEdit->setReadOnly(false);
  ui->directInputPlainTextEdit->setPlainText("123456789");
  ui->hexViewCheckBox->setChecked(false);
  ui->crcInputDataTypeComboBox->setCurrentIndex(0);
  ui->crcInputDataTypeComboBox->setEnabled(true);
  ui->crcCalculatePushButton->setEnabled(true);

  // reset all the values
  m_crc_calc_tab.setInputFileDir(".");
  m_crc_calc_tab.setInputFileName("");
  m_crc_calc_tab.clearInputData();
}


void
MainWindow::on_crcInputFromFileRadioButton_toggled(bool checked)
{
  if (checked)
  {
    // enable the file input options
    ui->crcInputFilePathLineEdit->setEnabled(true);
    ui->crcCalcOpenFilePushButton->setEnabled(true);
    ui->crcCalculatePushButton->setEnabled(true);

    // clear the input area
    ui->directInputPlainTextEdit->clear();
    ui->directInputPlainTextEdit->setReadOnly(true);

    // enable the datatype option and uncheck Hex View
    ui->crcInputDataTypeComboBox->setEnabled(true);
    ui->hexViewCheckBox->setChecked(false);

    // clear the input data
    m_crc_calc_tab.setInputData("", DataType::kDATATYPE_UNKNOWN);
    m_crc_calc_tab.setInputDataFromFile(true);

    // clear the result fields
    ui->crcResultFld->clear();

    // check if there is file info exists and update content type
    QString filename = ui->crcInputFilePathLineEdit->text().trimmed();

    if (filename.size())
    {
      QFileInfo fileinfo(filename);

      if (fileinfo.exists())
      {
        m_crc_calc_tab.setInputFileDir(fileinfo.path());
        m_crc_calc_tab.setInputFileName(filename);
        ui->crcInputFilePathLineEdit->setText(filename);

        QString    mimetype = getFileMimeType(filename);
        DataType   datatype = getCurrentDataTypeOption();
        QByteArray ba       = getFilePreviewContentBytes(filename, datatype, constants::kOneMegaBytes);
        m_crc_calc_tab.setInputDataBytes(ba);
        m_crc_calc_tab.setInputDataTypeByType(datatype);

        bool istextfile = mimetype.startsWith("text", Qt::CaseInsensitive);

        if (datatype == DataType::kDATATYPE_ASCII_ENCODED)
        {
          if (istextfile)
          {
            ui->directInputPlainTextEdit->setPlainText(ba.toStdString().c_str());
            ui->hexViewCheckBox->setChecked(false);
            ui->hexViewCheckBox->setEnabled(true);
            ui->crcInputDataTypeComboBox->setEnabled(true);
          }
          else
          {
            pushHexDumpQByteArrayOnThread(ba);
            ui->hexViewCheckBox->setEnabled(true);
            ui->hexViewCheckBox->setChecked(true);
            ui->crcInputDataTypeComboBox->setEnabled(true);
          }
        }
        else if (datatype == DataType::kDATATYPE_HEX_ENCODED)
        {
          ui->directInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
          ui->crcInputDataTypeComboBox->setEnabled(true);
          ui->hexViewCheckBox->setEnabled(true);
          ui->hexViewCheckBox->setChecked(false);
        }

        if (mimetype.isEmpty())
        {
          mimetype = "unknown";
        }

        QFileInfo fileinfo(filename);
        qint64    totalsize = fileinfo.size();
        // INDENT_DISABLE
        QString   statusmsg = QString("File type: %1, size: %2 bytes, preview size: %3 bytes")
                                .arg(mimetype)
                                .arg(totalsize)
                                .arg(ba.size());
        // INDENT_ENABLE
        statusBar()->showMessage(statusmsg, 0);
      }
    }
  }
}


void
MainWindow::on_crcCalcExportToFilePushButton_clicked(bool checked)
{
  (void)checked;

  if (ui->crcResultFld->text().replace(" ", "").length() == 0)
  {
    QMessageBox::information(this, QCoreApplication::applicationName(), tr("Empty CRC result!"));
    return;
  }

  QString fileName =
    QFileDialog::getSaveFileName(this,
                                 tr("Save CRC Result As"),
                                 "untitled.txt",
                                 tr("Text files (*.txt);;All files (*.*)"));

  if (fileName.isEmpty())
  {
    return;
  }
  else
  {
    QFile file(fileName);

    if (!file.open(QIODevice::WriteOnly))
    {
      QMessageBox::critical(this, tr("Unable to open file"), file.errorString());
      return;
    }

    file.write(ui->crcResultFld->text().toUtf8());
    file.close();
  }
}


bool
MainWindow::crcCalcWidthInputIsValid()
{
  ErrorCode status   = ErrorCode::kERROR_NO_ERROR;
  QString   widthstr = ui->paramWidthValueLineEdit->text().trimmed();

  status = m_crc_calc_tab.setParamWidthString(widthstr);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    // rewrite the input
    ui->paramWidthValueLineEdit->setText(QString::number(m_crc_calc_tab.getParamWidthValue(), 10));
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC width input '%1' is invalid:\n%2")).arg(widthstr).arg(ErrorCodeString(status)));
    ui->paramWidthValueLineEdit->setFocus();
    return false;
  }
}


bool
MainWindow::crcCalcPolyInputIsValid()
{
  QString     pstr = ui->paramPolynomialValueLineEdit->text().trimmed();
  CrcPolyRepr rep  = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;

  if (ui->polyKoopmanRepRadioButton->isChecked())
  {
    rep = CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
  }
  else if (ui->polyNormalRepRadioButton->isChecked())
  {
    rep = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  }
  else if (ui->polyReciprocalRepRadioButton->isChecked())
  {
    rep = CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL;
  }
  else if (ui->polyReversedRepRadioButton->isChecked())
  {
    rep = CrcPolyRepr::kCRC_POLY_REPR_REVERSED;
  }
  else
  {
    ui->polyNormalRepRadioButton->setChecked(true);
    rep = CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  }

  ErrorCode status = ErrorCode::kERROR_NO_ERROR;
  status = m_crc_calc_tab.setParamPolyString(pstr, rep);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    QString txt = m_crc_calc_tab.getParamPolyString(rep);
    ui->paramPolynomialValueLineEdit->setText(txt);
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC polynomial input '%1' is invalid:\n%2")).arg(pstr).arg(ErrorCodeString(
                                                                                                   status)));
    ui->paramPolynomialValueLineEdit->setFocus();
    return false;
  }
}


bool
MainWindow::crcCalcInitInputIsValid()
{
  QString istr     = ui->paramInitValueLineEdit->text().trimmed();
  bool    isdirect = false;

  if (ui->directInitRadioButton->isChecked())
  {
    isdirect = true;
  }
  else if (ui->nondirectInitRadioButton->isChecked())
  {
    isdirect = false;
  }
  else
  {
    ui->directInitRadioButton->setChecked(true);
    isdirect = true;
  }

  ErrorCode status = m_crc_calc_tab.setParamInitString(istr, isdirect);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    ui->paramInitValueLineEdit->setText(m_crc_calc_tab.getParamInitString(isdirect));
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC init input '%1' is invalid:\n%2")).arg(istr).arg(ErrorCodeString(status)));
    ui->paramInitValueLineEdit->setFocus();
    setInitRadioButtonChecked(isdirect);
    return false;
  }
}


bool
MainWindow::crcCalcXorOutInputIsValid()
{
  QString   xstr   = ui->paramXorOutValueLineEdit->text();
  ErrorCode status = ErrorCode::kERROR_NO_ERROR;

  status = m_crc_calc_tab.setParamXorOutString(xstr);

  if (status == ErrorCode::kERROR_NO_ERROR)
  {
    ui->paramXorOutValueLineEdit->setText(m_crc_calc_tab.getParamXorOutString());
    return true;
  }
  else
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC xor input '%1' is invalid:\n%2")).arg(xstr).arg(ErrorCodeString(status)));
    ui->paramXorOutValueLineEdit->setFocus();
    return false;
  }
}


void
MainWindow::on_crcCalculatePushButton_clicked()
{
  if (m_crcIsCalculating)
  {
    if (m_crcCalculateThread.isRunning())
    {
      m_crcCalculateThread.requestInterruption();
    }

    return;
  }

  if (  !crcCalcWidthInputIsValid()
     || !crcCalcPolyInputIsValid()
     || !crcCalcInitInputIsValid()
     || !crcCalcXorOutInputIsValid())
  {
    return;
  }

  // now the model parameters are validated.
  // update the model name
  if (ui->predefinedAlgorithmsRadioButton->isChecked() == false)
  {
    m_crc_calc_tab.setAlgorithmName(m_crc_calc_tab.generateCustomAlgorithmName());
    m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());
    uint128_t check = m_crcCalculatorSolver->calculateCheck();
    ui->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, m_crc_calc_tab.getParamWidthValue()));
    m_crc_calc_tab.setParamCheckValue(check);
  }

  // updateCRCParamsGroupUI(m_crctab.getAlgorithmParameters());

  // data is from file
  std::size_t flag = 0;

  if (ui->crcInputFromFileRadioButton->isChecked())
  {
    if (!crcCalcValidateInputFilename())
    {
      return;
    }

    m_crc_calc_tab.setInputDataFromFile(true);
    m_crc_calc_tab.setInputFileName(ui->crcInputFilePathLineEdit->text());
    m_crc_calc_tab.setInputDataTypeStr(ui->crcInputDataTypeComboBox->currentText());
    flag |= constants::kFlagInputFromFile;
    LOG_TRACE("input file %s is validated", ui->crcInputFilePathLineEdit->text().toStdString().c_str());

#ifdef SUPPORT_IGNORE_LINE_FEED_CHARACTER

    // check if  we need ignore the newline characters
    if (m_crctab.getCurrentInputDataType() == DataType::kDATATYPE_ASCIISTRING)
    {
      QMessageBox::StandardButton reply;
      reply = QMessageBox::question(this,
                                    "Ignore Newline Characters",
                                    "Do you want to igonre the newline characters in this text file?",
                                    QMessageBox::Yes | QMessageBox::No);

      if (reply == QMessageBox::Yes)
      {
        flag |= constants::kFlagIgnoreLineBreak;
        LOG_TRACE("newline characters will be ignored, flag = 0x%lX", flag);
      }
    }
#endif
    ui->crcResultFld->setText("Calculating ...");

    // disable the GUI input
    ui->crcCalculatePushButton->setText("Stop Calculation");
    m_crcIsCalculating = true;
    ui->directInputPlainTextEdit->setReadOnly(true);

    // start calculation
    runCrcCalculationThread(m_crc_calc_tab.getAlgorithmParameters(),
                            m_crc_calc_tab.getInputFileName(),
                            m_crc_calc_tab.getCurrentInputDataType(),
                            QByteArray(),
                            flag);
  }
  else
  { // data is from direct input plaintextedit
    m_crc_calc_tab.setInputDataFromFile(false);
    ui->crcCalculatePushButton->setEnabled(false);
    ui->crcCalculatePushButton->repaint();
    ui->directInputPlainTextEdit->setReadOnly(true);

    m_crc_calc_tab.setInputDataTypeStr(ui->crcInputDataTypeComboBox->currentText());
    m_crc_calc_tab.setInputData(ui->directInputPlainTextEdit->toPlainText(), m_crc_calc_tab.getCurrentInputDataType());

    if (getCurrentDataTypeOption() == DataType::kDATATYPE_ASCII_ENCODED)
    {
      ui->directInputPlainTextEdit->setPlainText(m_crc_calc_tab.getInputDataStr());
    }
    else if (getCurrentDataTypeOption() == DataType::kDATATYPE_HEX_ENCODED)
    {
      ui->directInputPlainTextEdit->setPlainText(m_crc_calc_tab.getInputDataByteArray().toHex(' ').toUpper());
    }

    runCrcCalculationThread(m_crc_calc_tab.getAlgorithmParameters(),
                            "",
                            m_crc_calc_tab.getCurrentInputDataType(),
                            m_crc_calc_tab.getInputDataByteArray(),
                            flag);
  }
}


void
MainWindow::on_crcCalcShowLookupTablePushButton_clicked()
{
  if (crcCalcWidthInputIsValid())
  {
    if (m_crc_calc_tab.getParamWidthValue() > 64)
    {
      QMessageBox::critical(this, QCoreApplication::applicationName(), tr("CRC width should be 64 bits or less."));
      ui->paramWidthValueLineEdit->setFocus();
      return;
    }
  }
  else
  {
    return;
  }

  if (  !crcCalcPolyInputIsValid()
     || !crcCalcInitInputIsValid()
     || !crcCalcXorOutInputIsValid())
  {
    return;
  }

  CrcLookupTableDialog *lut = new (std::nothrow) CrcLookupTableDialog(this);

  if (!lut)
  {
    return;
  }

  lut->setAttribute(Qt::WA_DeleteOnClose, true);
  m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());
  lut->updateLutStr(m_crcCalculatorSolver->getLookupTableStr(), m_crcCalculatorSolver->getSlicingBy8LookupTableStr());
  lut->updateCRCModelInfo(m_crc_calc_tab.getAlgorithmParameters());

  if (lut->isMinimized() == true)
  {
    lut->showNormal();
  }
  else
  {
    lut->show();
  }

  lut->raise();
  lut->activateWindow();
}


void
MainWindow::on_predefinedAlgorithmsRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui->crcParamGrpBox->setEnabled(false);
    ui->algorithmsComboBox->setEnabled(true);
    ui->crcCalcShowLookupTablePushButton->setEnabled(true);
    ui->crcCheckValueLabel->setEnabled(true);
    ui->crcResultFld->clear();
    int index = ui->algorithmsComboBox->currentIndex();

    if (m_crc_calc_tab.getAlgorithms().size())
    {
      m_crc_calc_tab.setAlgorithmParameters(m_crc_calc_tab.getAlgorithms()[index]);
      crcCalcUpdateParamsGroupUI(m_crc_calc_tab.getAlgorithmParameters());
    }
  }
  else
  {
    ui->crcParamGrpBox->setEnabled(true);
    ui->algorithmsComboBox->setEnabled(false);
  }
}


void
MainWindow::on_polyNormalRepRadioButton_clicked(bool checked)
{
  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_NORMAL);
  }
}


void
MainWindow::on_polyReciprocalRepRadioButton_clicked(bool checked)
{
  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL);
  }
}


void
MainWindow::on_polyReversedRepRadioButton_clicked(bool checked)
{
  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_REVERSED);
  }
}


void
MainWindow::on_polyKoopmanRepRadioButton_clicked(bool checked)
{
  if (checked)
  {
    polyReprentationRadioButtonClicked(CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN);
  }
}


void
MainWindow::on_algorithmsComboBox_currentIndexChanged(const int index)
{
  if (m_crc_calc_tab.getAlgorithms().size())
  {
    m_crc_calc_tab.setAlgorithmParameters(m_crc_calc_tab.getAlgorithms()[index]);
    crcCalcUpdateParamsGroupUI(m_crc_calc_tab.getAlgorithmParameters());
  }
}


void
MainWindow::on_customAlgorithmRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui->crcParamGrpBox->setEnabled(true);
    /* disable the predefined ones */
    ui->algorithmsComboBox->setEnabled(false);
    ui->paramCheckValueLineEdit->setEnabled(false);
    ui->paramCheckValueLineEdit->setText("0");
    ui->crcCheckValueLabel->setEnabled(false);
    ui->crcResultFld->clear();
    m_crc_calc_tab.setAlgorithmName(QString("custom"));
    m_crc_calc_tab.setParamCheckString(QString("0"));
  }
}


void
MainWindow::initValueTypeRadioButtonClicked(const bool &isdirect)
{
  ErrorCode status     = ErrorCode::kERROR_NO_ERROR;
  bool      currentint = m_crc_calc_tab.isActiveParamInitDirect();

  if (currentint != isdirect)
  {
    // validate width value
    QString widthstr = ui->paramWidthValueLineEdit->text();

    status = m_crc_calc_tab.setParamWidthString(widthstr);

    if (status != ErrorCode::kERROR_NO_ERROR)
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC width input '%1' is invalid:\n%1")).arg(widthstr).arg(ErrorCodeString(
                                                                                                    status)));
      ui->paramWidthValueLineEdit->setFocus();
      setInitRadioButtonChecked(currentint);
      return;
    }

    // validate polynominal value
    QString polystr = ui->paramPolynomialValueLineEdit->text();

    if (m_crc_calc_tab.setParamPolyString(polystr, getCurrentGuiPolyRep()) != ErrorCode::kERROR_NO_ERROR)
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC polynominal input '%1' is invalid!")).arg(polystr));
      ui->paramPolynomialValueLineEdit->setFocus();
      setInitRadioButtonChecked(currentint);
      return;
    }

    // validate the initial value now
    QString   initstr = ui->paramInitValueLineEdit->text().trimmed();
    ErrorCode status  = m_crc_calc_tab.setParamInitString(initstr, m_crc_calc_tab.isActiveParamInitDirect());

    if (status == ErrorCode::kERROR_NO_ERROR)
    {
      QString txt = m_crc_calc_tab.getParamInitString(isdirect);
      ui->paramInitValueLineEdit->setText(txt);
      m_crc_calc_tab.setParamInitString(txt, isdirect);
    }
    else
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("CRC init input '%1' is invalid:\n%2")).arg(initstr).arg(ErrorCodeString(status)));
      ui->paramInitValueLineEdit->setFocus();
      setInitRadioButtonChecked(currentint);
    }
  }
}


void
MainWindow::on_nondirectInitRadioButton_clicked(bool checked)
{
  if (checked)
  {
    initValueTypeRadioButtonClicked(false);
  }
}


void
MainWindow::on_directInitRadioButton_clicked(bool checked)
{
  if (checked)
  {
    initValueTypeRadioButtonClicked(true);
  }
}


void
MainWindow::on_crcDirectInputRadioButton_toggled(bool checked)
{
  if (checked)
  {
    // disable the file input options
    ui->crcInputFilePathLineEdit->setDisabled(true);
    ui->crcCalcOpenFilePushButton->setDisabled(true);
    ui->crcCalculatePushButton->setEnabled(true);

    // clear the input area
    ui->directInputPlainTextEdit->clear();
    ui->directInputPlainTextEdit->setReadOnly(false);
    ui->directInputPlainTextEdit->setEnabled(true);

    // enable the datatype option and uncheck Hex View
    ui->hexViewCheckBox->setChecked(false);
    ui->crcInputDataTypeComboBox->setEnabled(true);
    ui->crcInputDataTypeComboBox->setCurrentText(constants::kDataTypeRegularEncodedDataStr);

    // clear the input data
    m_crc_calc_tab.setInputData("", DataType::kDATATYPE_ASCII_ENCODED);
    m_crc_calc_tab.setInputDataFromFile(false);

    // clear the result fields
    ui->crcResultFld->clear();

    // clear the status bar message
    statusBar()->clearMessage();
  }
}


bool
MainWindow::crcCalcValidateInputFilename()
{
  /* check the file exists or not */
  QString filename = ui->crcInputFilePathLineEdit->text();

  if (filename.isEmpty())
  {
    QMessageBox::critical(this, QCoreApplication::applicationName(), tr("Input filename is empty!"));
    return false;
  }

  if (QFileInfo(filename).exists())
  {
    m_crc_calc_tab.setInputFileDir(QFileInfo(filename).path());
    m_crc_calc_tab.setInputFileName(filename);
  }
  else
  {
    m_crc_calc_tab.setInputFileDir(".");
    m_crc_calc_tab.setInputFileName("");
    QString msg = QString("Invalid filename: ") + filename;

    QMessageBox::critical(this, QCoreApplication::applicationName(), tr(msg.toStdString().c_str()));
    return false;
  }

  return true;
}


void
MainWindow::on_hexDumpQByteArrayDone(const QString &result)
{
  LOG_TRACE(" received hexDumpQByteArray Done");
  ui->directInputPlainTextEdit->setPlainText(result);
  m_hexDumpQByteArrayThread.quit();
  m_hexDumpQByteArrayThread.wait();
}


void
MainWindow::pushHexDumpQByteArrayOnThread(const QByteArray &bytes)
{
  if (m_hexDumpQByteArrayThread.isRunning())
  {
    return;
  }

  CRCWorker *worker = new CRCWorker;

  worker->moveToThread(&m_hexDumpQByteArrayThread);
  connect(&m_hexDumpQByteArrayThread, &QThread::finished, worker, &QObject::deleteLater);
  connect(this, &MainWindow::startHexDumpQBytesArray, worker, &CRCWorker::on_startHexDumpQByteArray);
  connect(worker, &CRCWorker::dumpQByteArrayDone, this, &MainWindow::on_hexDumpQByteArrayDone);
  m_hexDumpQByteArrayThread.start();

  emit startHexDumpQBytesArray(bytes);
  LOG_TRACE("emit startHexDumpQBytesArray");
}


void
MainWindow::runCrcCalculationThread(const CrcParams   &model,
                                    const QString     &filename,
                                    const DataType    filetype,
                                    const QByteArray  &data,
                                    const std::size_t flag)
{
  //// enable the progress bar
  // m_progressBar->hide();
  // m_progressBar->setRange(0, 100);
  // m_progressBar->setValue(0);
  // m_progressBar->showNormal();

  m_crcCalculatorSolver->setupCrcModel(model);
  m_crcCalculatorSolver->moveToThread(&m_crcCalculateThread);
  m_crcCalculateThread.start();
  emit startCrcCalculation(filename, filetype, data, flag);
}


void
MainWindow::runCrcSearchPolyThreads(const QByteArray &data1,
                                    const QByteArray &data2,
                                    const int        width,
                                    const quint64    polystart,
                                    const quint64    polyend,
                                    const bool       refin,
                                    const bool       refout)
{
  int total = m_crcSearchSolverList.size();

  for (int i = 0; i < total; i++)
  {
    CrcSolver *solver = m_crcSearchSolverList[i];
    solver->setId(i);
    QThread   *thread = m_crcFinderThreadsList[i];
    thread->setObjectName(QString("polysearchthread%1").arg(i));
    solver->moveToThread(thread);
    thread->start();
    m_crcFinderSearchTasksStatus |= (1 << i);
    connect(this, &MainWindow::startCrcSearchPoly, solver, &CrcSolver::on_startCrcPolySearch, Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchCompleted,
            this,
            &MainWindow::on_crcFinderSearchCompleted,
            Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchPolyNewPoly,
            this,
            &MainWindow::on_crcFinderSearchPolyNewPoly,
            Qt::UniqueConnection);
    connect(this, &MainWindow::pauseCrcPolySearch, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    connect(thread, &QThread::finished, this, &MainWindow::crcFinderSearchThreadsFinished, Qt::UniqueConnection);

    if (i == 0)
    {
      // connect(solver, &CrcSolver::progressBarUpdated, this, &MainWindow::on_progressUpdated, Qt::UniqueConnection);
      connect(solver, &CrcSolver::updateStatusBarMessage, this, &MainWindow::on_updateStatusBarMessage);
      WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);

      if (wipdialog)
      {
        wipdialog->setType(wipDialogType::kWIP_DIALOG_CRC_POLY_SEARCH);
        wipdialog->setWindowTitle("Searching for polynominal");
        wipdialog->setAttribute(Qt::WA_DeleteOnClose, true);
        connect(solver,
                &CrcSolver::updateWipGuiInfo,
                wipdialog,
                &WorkInProgressDialog::on_updateGuiInfo,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipStopPushButtonClicked,
                this,
                &MainWindow::on_crcWipStopPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipPausePushButtonClicked,
                this,
                &MainWindow::on_crcWipPausePushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipBackgroundPushButtonClicked,
                this,
                &MainWindow::crcWipBackgroundPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
        wipdialog->showNormal();
        wipdialog->raise();
        wipdialog->activateWindow();
      }
    }

    int  tag = (total << 8) | i;
    emit startCrcSearchPoly(data1, data2, width, polystart, polyend, refin, refout, tag);
    ui->crcFinderSearchNowPushButton->setText("Stop Search");
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_WORKING;
  }
}


void
MainWindow::runCrcSearchParamsThreads(const QByteArray &data1,
                                      const QByteArray &data2,
                                      const QByteArray &data3,
                                      const int        width,
                                      const quint64    polystart,
                                      const quint64    polyend,
                                      const quint64    init,
                                      const quint64    xorout,
                                      const bool       refin,
                                      const bool       refout)
{
  int total = m_crcSearchSolverList.size();

  for (int i = 0; i < total; i++)
  {
    CrcSolver *solver = m_crcSearchSolverList[i];
    solver->setId(i);
    QThread   *t = m_crcFinderThreadsList[i];
    t->setObjectName(QString("polysearchthread%1").arg(i));
    solver->moveToThread(t);
    t->start();
    m_crcFinderSearchTasksStatus |= (1 << i);
    connect(this, &MainWindow::startCrcSearchParams, solver, &CrcSolver::on_startCrcParamsSearch, Qt::UniqueConnection);
    connect(solver,
            &CrcSolver::crcFinderSearchParamsDone,
            this,
            &MainWindow::on_crcFinderSearchCompleted,
            Qt::UniqueConnection);

    connect(solver,
            &CrcSolver::crcFinderSearchParamsNewParam,
            this,
            &MainWindow::on_crcFinderSearchParamsNewParam,
            Qt::UniqueConnection);

    connect(this, &MainWindow::pauseCrcPolySearch, solver, &CrcSolver::on_pauseCrcSearch, Qt::UniqueConnection);
    connect(t, &QThread::finished, this, &MainWindow::crcFinderSearchThreadsFinished, Qt::UniqueConnection);

    if (i == 0)
    {
      // connect(solver, &CrcSolver::progressBarUpdated, this, &MainWindow::on_progressUpdated, Qt::UniqueConnection);
      connect(solver, &CrcSolver::updateStatusBarMessage, this, &MainWindow::on_updateStatusBarMessage);
      WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);

      if (wipdialog)
      {
        wipdialog->setType(wipDialogType::kWIP_DIALOG_CRC_POLY_SEARCH);
        wipdialog->setWindowTitle("Searching for CRC Models");
        wipdialog->setAttribute(Qt::WA_DeleteOnClose, true);
        connect(solver,
                &CrcSolver::updateWipGuiInfo,
                wipdialog,
                &WorkInProgressDialog::on_updateGuiInfo,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipStopPushButtonClicked,
                this,
                &MainWindow::on_crcWipStopPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipPausePushButtonClicked,
                this,
                &MainWindow::on_crcWipPausePushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog,
                &WorkInProgressDialog::wipBackgroundPushButtonClicked,
                this,
                &MainWindow::crcWipBackgroundPushButtonClicked,
                Qt::UniqueConnection);

        connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
        wipdialog->showNormal();
        wipdialog->raise();
        wipdialog->activateWindow();
      }
    }

    int  tag = (total << 8) | i;
    emit startCrcSearchParams(data1, data2, data3, width, polystart, polyend, init, xorout, refin, refout, tag);
    ui->crcFinderSearchNowPushButton->setText("Stop Search");
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_WORKING;
  }
}


void
MainWindow::on_crcCalculationDone(const uint128_t &result, std::size_t processed, bool cancelled)
{
  m_crcCalculateThread.quit();
  m_crcCalculateThread.wait();

  quint64 hi, low;
  utils::decompose128(result, hi, low);
  QString resultstr = utils::uint128ToHexString(result, m_crc_calc_tab.getParamWidthValue());
  ui->crcResultFld->setText(resultstr);
  ui->crcResultFld->setReadOnly(true);

  ui->crcCalculatePushButton->setEnabled(true);
  ui->directInputPlainTextEdit->setEnabled(true);
  ui->directInputPlainTextEdit->setReadOnly(false);
  // m_progressBar->hide();
  ui->crcCalculatePushButton->setText("Calculate Now");
  m_crcIsCalculating = false;

  if (!cancelled)
  {
    statusBar()->showMessage(QString(tr("CRC calculation completed, processed %1 bytes")).arg(processed), 0);
  }
  else
  {
    statusBar()->showMessage(QString(tr("CRC calculation cancelled, processed %1 bytes")).arg(processed), 0);
  }
}


void
MainWindow::on_crcCpToClpBtn_clicked()
{
  m_clipboard->setText(ui->crcResultFld->text());
}


void
MainWindow::on_crcmodelInfoCTabChanged(const CrcParams &crcmodel)
{
  m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());
}


CrcPolyRepr
MainWindow::getCurrentGuiPolyRep() const
{
  if (ui->polyNormalRepRadioButton->isChecked())
  {
    return CrcPolyRepr::kCRC_POLY_REPR_NORMAL;
  }
  else if (ui->polyReversedRepRadioButton->isChecked())
  {
    return CrcPolyRepr::kCRC_POLY_REPR_REVERSED;
  }
  else if (ui->polyReciprocalRepRadioButton->isChecked())
  {
    return CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL;
  }
  else if (ui->polyKoopmanRepRadioButton->isChecked())
  {
    return CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
  }
  else
  {
    ui->polyNormalRepRadioButton->setChecked(true);
    return CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN;
  }
}


bool
MainWindow::isCurrentGuiInitDirect() const
{
  if (ui->directInitRadioButton->isChecked())
  {
    return true;
  }
  else if (ui->nondirectInitRadioButton->isChecked())
  {
    return false;
  }
  else
  {
    ui->directInitRadioButton->setChecked(true);
    return true;
  }
}


DataType
MainWindow::getCurrentDataTypeOption() const
{
  int      index = ui->crcInputDataTypeComboBox->currentIndex();
  DataType res   = DataType::kDATATYPE_UNKNOWN;

  switch (index)
  {
    case 0:
      res = DataType::kDATATYPE_ASCII_ENCODED;
      break;

    case 1:
      res = DataType::kDATATYPE_HEX_ENCODED;
      break;

    default:
      res = DataType::kDATATYPE_UNKNOWN;
      break;
  }

  return res;
}


bool
MainWindow::textFileHasMultipleLines(const QString &filename)
{
  if (filename.isEmpty())
  {
    return false;
  }

  QFile inputfile(filename);

  if (inputfile.open(QIODevice::ReadOnly))
  {
    QTextStream in(&inputfile);
    int         linecounter = 0;

    while (!in.atEnd())
    {
      QString line = in.readLine();
      Q_UNUSED(line) linecounter++;

      if (linecounter > 1)
      {
        inputfile.close();
        return true;
      }
    }

    inputfile.close();

    if (linecounter <= 1)
    {
      return false;
    }
    else
    {
      return true;
    }
  }
  else
  {
    return false;
  }
}


QString
MainWindow::getFileMimeType(const QString &filename)
{
  if (filename.isEmpty())
  {
    return "";
  }

  QMimeDatabase   mimeDatabase;
  const QFileInfo fi(filename);
  const QMimeType mimeType = mimeDatabase.mimeTypeForFile(fi);
  return mimeType.name();
}


QByteArray
MainWindow::getFilePreviewContentBytes(QString &filename, DataType type, std::size_t requestsize)
{
  if (  filename.isEmpty()
     || (requestsize == 0))
  {
    return "";
  }

  QFile           inputfile(filename);
  QFile::OpenMode flag = QIODevice::ReadOnly;
  QByteArray      content;
  content.clear();

  if (inputfile.open(flag))
  {
    qint64 totalsize = inputfile.size();
    requestsize = requestsize < totalsize ? requestsize : totalsize;


    // calculate necessary memory size
    int         buffermax  = requestsize < constants::kMaxMemorySize ? requestsize : constants::kMaxMemorySize;
    int         buffermin  = buffermax < constants::kMinMemorySize ? buffermax : constants::kMinMemorySize;
    std::size_t buffersize = buffermax;
    char        *buffer    = static_cast<char *>(utils::requestMemory(buffermax, buffermin, buffersize));

    if (buffer == nullptr)
    {
      on_memoryAllocationFailure(buffermin);
      return content;
    }


    // read file contents
    qint64 readsize = 0;

    while (readsize < requestsize)
    {
      ::memset(buffer, 0, buffersize);
      int reading = inputfile.read(buffer, buffersize);

      if (reading == 0)
      {
        QString extra = QString(tr("Expect to read %1 bytes, only read %2 bytes")).arg(requestsize).arg(readsize);
        on_openFileReadFailed(filename, inputfile.errorString(), extra);
        inputfile.close();
        return content;
      }

      readsize += reading;
      content.append(buffer, reading);
    }

    // cleanup
    inputfile.close();
    delete buffer;
    buffer = nullptr;

    if (type == DataType::kDATATYPE_HEX_ENCODED)
    {
      QByteArray hexbytes = QByteArray::fromHex(content);
      return hexbytes;
    }

    return content;
  }
  else
  {
    on_openFileReadFailed(filename, inputfile.errorString(), "");
    return content;
  }
}


void
MainWindow::setPolyRepRadioButtonChecked(CrcPolyRepr rep)
{
  switch (rep)
  {
    case CrcPolyRepr::kCRC_POLY_REPR_NORMAL:
      ui->polyNormalRepRadioButton->setChecked(true);
      break;

    case CrcPolyRepr::kCRC_POLY_REPR_REVERSED:
      ui->polyReversedRepRadioButton->setChecked(true);

      break;

    case CrcPolyRepr::kCRC_POLY_REPR_RECIPROCAL:
      ui->polyReciprocalRepRadioButton->setChecked(true);

      break;

    case CrcPolyRepr::kCRC_POLY_REPR_KOOPMAN:
      ui->polyKoopmanRepRadioButton->setChecked(true);

      break;

    default:
      break;
  }
}


bool
MainWindow::sameDataDiffCrc(QByteArray &data1, QByteArray &data2, int bits)
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  int     crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  int     databytes = data1.size();
  quint64 crc1      = utils::extractCrcValue(data1, bits);
  quint64 crc2      = utils::extractCrcValue(data2, bits);
  return (data1.left(databytes - crcbytes) == data2.left(databytes - crcbytes))
         && (crc1 != crc2);
}


bool
MainWindow::diffDataSameCrc(QByteArray &data1, QByteArray &data2, int bits)
{
  if (data1.size() != data2.size())
  {
    return false;
  }

  int     crcbytes  = (bits + CHAR_BIT - 1) / CHAR_BIT;
  int     databytes = data1.size();
  quint64 crc1      = utils::extractCrcValue(data1, bits);
  quint64 crc2      = utils::extractCrcValue(data2, bits);
  return (data1.left(databytes - crcbytes) != data2.left(databytes - crcbytes))
         && (crc1 == crc2);
}


void
MainWindow::searchPolyOnly(QByteArray &data1,
                           QByteArray &data2,
                           int        width,
                           quint64    startpoly,
                           quint64    endpoly,
                           bool       refin,
                           bool       refout)
{
  Q_UNUSED(data1) Q_UNUSED(data2) Q_UNUSED(width) Q_UNUSED(startpoly) Q_UNUSED(endpoly) Q_UNUSED(refin) Q_UNUSED(refout)
}


void
MainWindow::searchCrcParams(QByteArray &data1,
                            QByteArray &data2,
                            QByteArray &data3,
                            int        width,
                            quint64    startpoly,
                            quint64    endpoly,
                            quint64    initval,
                            quint64    xorval,
                            bool       refin,
                            bool       refout)
{
}


void
MainWindow::clearCrcFinderResultFields()
{
  // clear previous search result
  m_crcFinderResult.clear();
  ui->crcFinderResultComboBox->clear();
  ui->crcFinderResultWidthValueLineEdit->clear();
  ui->crcFinderResultInitValueLineEdit->clear();
  ui->crcFinderResultPolyValueLineEdit->clear();
  ui->crcFinderResultXorOutValueLineEdit->clear();
  ui->crcFinderResultRefinValueLineEdit->clear();
  ui->crcFinderResultRefoutValueLineEdit->clear();
  ui->crcFinderResultCheckValueLineEdit->clear();
}


bool
MainWindow::crcFinderValidateInputData(QByteArray &data, const int &width, const int &dataid)
{
  // check if data is valid
  quint64 crcMask  = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;
  quint64 crcVal   = utils::extractCrcValue(data, width);
  int     crcBytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  // QString crcStr    = QString("%1").arg(crcVal, crcBytes * 2, 16, QChar('0')).toUpper();
  QString crcStr    = data.right(crcBytes).toHex().toUpper();
  QString crcHexStr = data.right(crcBytes).toHex(' ').toUpper();   // QByteArray(data.data() + data.size() - crcBytes, crcBytes).toHex(' ').toUpper();

  if (crcVal != (crcVal & crcMask))
  {
    /*INDENT_DISABLE*/
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("CRC value 0x%1 ( %2 ) defined in the last %3 bytes of data-%4 is out of range (%5 bits)"))
                            .arg(crcStr, crcHexStr, QString::number(crcBytes, 10), QString::number(dataid, 10), QString::number(width, 10)));
    /*INDENT_ENABLE*/

    return false;
  }

  return true;
}


bool
MainWindow::crcFinderValidateWidthStr(const QString &widthstr)
{
  ErrorCode status = m_crc_finder_tab.validateWidthStr(widthstr);

  if (status != ErrorCode::kERROR_NO_ERROR)
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          tr("CRC width input '%1' is invalid:\n%2").arg(widthstr).arg(ErrorCodeString(status)));
    return false;
  }

  return true;
}


void
MainWindow::crcFinderConfirmStopSearch()
{
  QMessageBox::StandardButton resBtn =
    QMessageBox::question(this,
                          QCoreApplication::applicationName(),
                          tr("Do you really want to stop this search process?\n"),
                          QMessageBox::No | QMessageBox::Yes,
                          QMessageBox::No);

  if (resBtn != QMessageBox::Yes)
  {
    return;
  }

  // continue to send signals to stop the search threads
  for (auto &thread: m_crcFinderThreadsList)
  {
    if (  thread
       && thread->isRunning())
    {
      thread->requestInterruption();
    }
    else
    {
      LOG_INFO("thread is not running....");
    }
  }
}


bool
MainWindow::crcFinderValidatePolyStr(const QString &polystr, bool start, int width)
{
  bool    res     = true;
  quint64 crcmask = (((Q_UINT64_C(1) << (width - 1)) - 1) << 1) | 1;

  if (polystr.isEmpty())
  {
    if (start)
    {
      ui->crcFinderPolyStartValueLineEdit->setText(QString::number(1, 16).toUpper());
      m_crc_finder_tab.setPolyStartVal(1);
      res = true;
    }
    else
    {
      ui->crcFinderPolyEndValueLineEdit->setText(QString::number(crcmask, 16).toUpper());
      m_crc_finder_tab.setPolyEndVal(crcmask);
      res = true;
    }
  }
  else
  {
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (start)
    {
      status = m_crc_finder_tab.validateStartPolyStr(polystr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui->crcFinderPolyStartValueLineEdit->setText(QString::number(m_crc_finder_tab.polyStartVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("Poly search start value '%1' is invalid:\n%2"))
                                .arg(polystr)
                                .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
    else
    {
      status = m_crc_finder_tab.validateEndPolyStr(polystr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui->crcFinderPolyEndValueLineEdit->setText(QString::number(m_crc_finder_tab.polyEndVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("Poly search end value '%1' is invalid:\n%2"))
                                .arg(polystr)
                                .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
  }

  return res;
}


bool
MainWindow::crcFinderValidateInitFinalStr(const QString &inputstr, bool init, int width)
{
  bool res = true;

  if (inputstr.isEmpty())
  {
    if (init)
    {
      ui->crcFinderInitValueLineEdit->setText(QString::number(0, 16).toUpper());
      m_crc_finder_tab.setInitVal(0);
      res = true;
    }
    else
    {
      ui->crcFinderXorOutValueLineEdit->setText(QString::number(0, 16).toUpper());
      m_crc_finder_tab.setXorVal(0);
      res = true;
    }
  }
  else
  {
    ErrorCode status = ErrorCode::kERROR_NO_ERROR;

    if (init)
    {
      status = m_crc_finder_tab.validateInitStr(inputstr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui->crcFinderInitValueLineEdit->setText(QString::number(m_crc_finder_tab.initVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("Xor Initial Value '%1' is invalid:\n%2"))
                                .arg(inputstr)
                                .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
    else
    {
      status = m_crc_finder_tab.validateXorOutStr(inputstr, width);

      if (status == ErrorCode::kERROR_NO_ERROR)
      {
        ui->crcFinderXorOutValueLineEdit->setText(QString::number(m_crc_finder_tab.xorVal(), 16).toUpper());
        res = true;
      }
      else
      {
        /*INDENT_DISABLE*/
        QMessageBox::critical(this,
                              QCoreApplication::applicationName(),
                              QString(tr("XorOut Value '%1' is invalid:\n%2"))
                                .arg(inputstr)
                                .arg(ErrorCodeString(status)));
        /*INDENT_ENABLE*/
        res = false;
      }
    }
  }

  return res;
}


bool
MainWindow::crcFinderValidateSameLenData(QByteArray &data1, QByteArray &data2, int width, int id1, int id2)
{
  if (data1 == data2)
  {
    // INDENT_DISABLE
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("The same data found in data-%1 and data-%2\n"
                                     "Please input different data sets with same length.")
                                 .arg(QString::number(id1, 10), QString::number(id2, 10))));
    // INDENT_ENABLE
    return false;
  }

  int     crc1bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc1str   = data1.left(data1.size() - crc1bytes).toHex().toUpper();
  QString crc1hex   = data1.right(crc1bytes).toHex().toUpper();
  int     crc2bytes = (width + CHAR_BIT - 1) / CHAR_BIT;
  QString crc2str   = data2.left(data2.size() - crc2bytes).toHex().toUpper();
  QString crc2hex   = data2.right(crc2bytes).toHex().toUpper();

  if (sameDataDiffCrc(data1, data2, width))
  {
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          QString(tr("Two data sets have same bytes, but they have different CRC values:\n"
                                     "CRC of data-%1: 0x%2 (%3)\n"
                                     "CRC of data-%4: 0x%5 (%6)")).arg(QString::number(id1, 10),
                                                                       crc1str,
                                                                       crc1hex,
                                                                       QString::number(id2, 10),
                                                                       crc2str,
                                                                       crc2hex));
    return false;
  }

  return true;
}


void
MainWindow::setInitRadioButtonChecked(bool direct)
{
  if (direct)
  {
    ui->directInitRadioButton->setChecked(true);
  }
  else
  {
    ui->nondirectInitRadioButton->setChecked(true);
  }
}


void
MainWindow::createCrcSearchThreads()
{
}


void
MainWindow::destroyCrcSearchThreads()
{
}


void
MainWindow::on_crcInputDataTypeComboBox_currentIndexChanged(int index)
{
  QString    futuretypestr = ui->crcInputDataTypeComboBox->currentText();
  DataType   futuretype    = DataType::kDATATYPE_UNKNOWN;
  QByteArray ba;
  bool       hexviewmode = false;

  if (ui->crcInputFromFileRadioButton->isChecked())
  {
    QString   filename = ui->crcInputFilePathLineEdit->text().trimmed();
    QString   filemime = getFileMimeType(filename);
    QFileInfo fileinfo(filename);
    qint64    totalsize  = fileinfo.size();
    bool      istextfile = filemime.startsWith("text", Qt::CaseInsensitive);

    if (fileinfo.exists())
    {
      if (futuretypestr.startsWith(constants::kDataTypeHexEncodedDataStr, Qt::CaseInsensitive))
      {
        ba         = getFilePreviewContentBytes(filename, DataType::kDATATYPE_HEX_ENCODED, constants::kOneMegaBytes);
        futuretype = DataType::kDATATYPE_HEX_ENCODED;
      }
      else if (futuretypestr.startsWith(constants::kDataTypeRegularEncodedDataStr, Qt::CaseInsensitive))
      {
        ba         = getFilePreviewContentBytes(filename, DataType::kDATATYPE_ASCII_ENCODED, constants::kOneMegaBytes);
        futuretype = DataType::kDATATYPE_ASCII_ENCODED;

        if (!istextfile)
        {
          hexviewmode = true;
        }
      }

      QString statusmsg =
        QString("File type: %1, size: %2 bytes, preview size: %3 bytes").arg(filemime).arg(totalsize).arg(ba.size());
      statusBar()->showMessage(statusmsg, 0);
    }
    else
    {
      // file does not exit, do nothing ...
    }
  }
  else
  {
    if (futuretypestr.startsWith(constants::kDataTypeHexEncodedDataStr, Qt::CaseInsensitive))
    {
      ba         = QByteArray::fromHex(ui->directInputPlainTextEdit->toPlainText().toStdString().c_str());
      futuretype = DataType::kDATATYPE_HEX_ENCODED;
    }
    else if (futuretypestr.startsWith(constants::kDataTypeRegularEncodedDataStr, Qt::CaseInsensitive))
    {
      ba         = QByteArray::fromStdString(ui->directInputPlainTextEdit->toPlainText().toStdString());
      futuretype = DataType::kDATATYPE_ASCII_ENCODED;
    }
  }

  if (ba.size())
  {
    m_crc_calc_tab.setInputDataBytes(ba);
    m_crc_calc_tab.setInputDataTypeStr(futuretypestr);

    if (futuretype == DataType::kDATATYPE_HEX_ENCODED)
    {
      ui->directInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
      ui->hexViewCheckBox->setChecked(false);
    }
    else
    {
      if (  hexviewmode
         || ui->hexViewCheckBox->isChecked())
      {
        pushHexDumpQByteArrayOnThread(ba);
        ui->hexViewCheckBox->setChecked(true);
      }
      else
      {
        ui->directInputPlainTextEdit->setPlainText(ba.toStdString().c_str());
        ui->hexViewCheckBox->setChecked(false);
      }
    }

    ui->crcInputDataTypeComboBox->setEnabled(true);
    ui->hexViewCheckBox->setEnabled(true);
  }
  else
  {
    m_crc_calc_tab.setInputData("", DataType::kDATATYPE_UNKNOWN);
    ui->crcInputDataTypeComboBox->setCurrentIndex(0);
    ui->crcInputDataTypeComboBox->setEnabled(true);
    ui->hexViewCheckBox->setEnabled(true);
    ui->hexViewCheckBox->setChecked(false);
  }

  // LOG_TRACE("current data type is %s", m_crcCalculator.getCurrentInputDataTypeStr().toStdString().c_str());
}


void
MainWindow::on_paramRefinCheckBox_toggled(bool checked)
{
  m_crc_calc_tab.setRefin(checked);
}


void
MainWindow::on_paramRefoutCheckBox_toggled(bool checked)
{
  m_crc_calc_tab.setRefout(checked);
}


void
MainWindow::on_crcGenerateSourceCodePushButton_clicked()
{
  if (crcCalcWidthInputIsValid())
  {
    if (m_crc_calc_tab.getParamWidthValue() > 64)
    {
      QMessageBox::critical(this, QCoreApplication::applicationName(), tr("CRC width should be 64 or less."));
      ui->paramWidthValueLineEdit->setFocus();
      return;
    }
  }
  else
  {
    return;
  }

  if (  !crcCalcPolyInputIsValid()
     || !crcCalcInitInputIsValid()
     || !crcCalcXorOutInputIsValid())
  {
    return;
  }

  // now the model parameters are validated.
  // update the model name
  if (ui->predefinedAlgorithmsRadioButton->isChecked() == false)
  {
    m_crc_calc_tab.setAlgorithmName(m_crc_calc_tab.generateCustomAlgorithmName());
    m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());
    uint128_t check = m_crcCalculatorSolver->calculateCheck();
    ui->paramCheckValueLineEdit->setText(utils::uint128ToHexString(check, m_crc_calc_tab.getParamWidthValue()));
    m_crc_calc_tab.setParamCheckValue(check);
  }

  crcCalcUpdateParamsGroupUI(m_crc_calc_tab.getAlgorithmParameters());

  QString defaultpath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  QString dirname     = QFileDialog::getExistingDirectory(this,
                                                          tr("Open Writable Directory"),
                                                          defaultpath,
                                                          QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

  if (dirname.isEmpty())
  {
    return;
  }

  QString algorithmname = m_crc_calc_tab.getAlgorithmName().toLower().replace("/", "_").replace("-", "_");

  m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());

  QString cfilename    = QDir(dirname).filePath(algorithmname + QString(".c"));
  QString hfilename    = QDir(dirname).filePath(algorithmname + QString(".h"));
  QString testfilename = QDir(dirname).filePath(algorithmname + QString("_test.c"));


  // check if files exist and allow to overwrite
  QVector<QString> existingfiles;

  if (QFile::exists(cfilename))
  {
    QFileInfo fileinfo(cfilename);
    existingfiles.push_back(fileinfo.fileName());
  }

  if (QFile::exists(hfilename))
  {
    QFileInfo fileinfo(hfilename);
    existingfiles.push_back(fileinfo.fileName());
  }

  if (QFile::exists(testfilename))
  {
    QFileInfo fileinfo(testfilename);
    existingfiles.push_back(fileinfo.fileName());
  }

  bool needtogenerate = false;

  if (existingfiles.size())
  {
    QMessageBox::StandardButton reply;
    QString msg;

    if (existingfiles.size() == 1)
    {
      msg  = "Are you sure you want to orverwrite following existing file in current directory?\n\n";
      msg += existingfiles[0];
      msg += "\n";
    }
    else
    {
      msg = "Are you sure you want to orverwrite following existing files in current directory?\n\n";

      for (int i = 0; i < existingfiles.size(); i++)
      {
        msg += existingfiles[i];
        msg += "\n";
      }
    }

    reply = QMessageBox::question(this, "Overwrite existing files", msg, QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes)
    {
      needtogenerate = true;
    }
    else
    {
      needtogenerate = false;
    }
  }
  else
  {
    needtogenerate = true;
  }

  if (needtogenerate)
  {
    m_crcCalculatorSolver->setupCrcModel(m_crc_calc_tab.getAlgorithmParameters());
    m_crcCalculatorSolver->generateSourceCodeToFile(dirname, algorithmname);
  }
}


void
MainWindow::on_hexViewCheckBox_clicked(bool checked)
{
  if (checked)
  {
    // if input is from file, do preview first
    if (ui->crcInputFromFileRadioButton->isChecked())
    {
      QString    filename = ui->crcInputFilePathLineEdit->text().trimmed();
      DataType   datatype = getCurrentDataTypeOption();
      QString    filemime = getFileMimeType(filename);
      QByteArray ba;

      if (m_crc_calc_tab.getCurrentInputDataType() == DataType::kDATATYPE_UNKNOWN)
      {
        ba = getFilePreviewContentBytes(filename, datatype, constants::kOneMegaBytes);
        m_crc_calc_tab.setInputDataBytes(ba);
        m_crc_calc_tab.setInputDataTypeByType(datatype);
      }
      else
      {
        ba = m_crc_calc_tab.getInputDataByteArray();
      }

      ui->crcCalculatePushButton->setEnabled(true);
      ui->directInputPlainTextEdit->setReadOnly(true);
      // ui->crcInputDataTypeComboBox->setEnabled(false);
      pushHexDumpQByteArrayOnThread(ba);
    }
    else
    {
      QString text = ui->directInputPlainTextEdit->toPlainText();

      if (text.size())
      {
        m_crc_calc_tab.setInputData(text, getCurrentDataTypeOption());
        ui->directInputPlainTextEdit->setReadOnly(true);
        ui->crcCalculatePushButton->setEnabled(false);
        // ui->crcInputDataTypeComboBox->setEnabled(false);
        pushHexDumpQByteArrayOnThread(m_crc_calc_tab.getInputDataByteArray());
      }
    }
  }
  else
  {
    if (ui->crcInputFromFileRadioButton->isChecked())
    {
      ui->directInputPlainTextEdit->setReadOnly(true);
    }
    else
    {
      ui->directInputPlainTextEdit->setReadOnly(false);
    }

    ui->crcInputDataTypeComboBox->setEnabled(true);
    ui->crcCalculatePushButton->setEnabled(true);

    if (getCurrentDataTypeOption() == DataType::kDATATYPE_HEX_ENCODED)
    {
      ui->directInputPlainTextEdit->setPlainText(m_crc_calc_tab.getInputDataByteArray().toHex(' ').toUpper());
    }
    else if (getCurrentDataTypeOption() == DataType::kDATATYPE_ASCII_ENCODED)
    {
      ui->directInputPlainTextEdit->setPlainText(m_crc_calc_tab.getInputDataStr());
    }
  }
}


void
MainWindow::on_directInputPlainTextEdit_textChanged()
{
  ui->crcResultFld->clear();
}


void
MainWindow::on_hexViewCheckBox_toggled(bool checked)
{
  if (checked)
  {
    ui->crcInputDataTypeComboBox->setEnabled(false);

    if (ui->crcInputFromFileRadioButton->isChecked())
    {
      ui->crcCalculatePushButton->setEnabled(true);
    }
    else
    {
      ui->crcCalculatePushButton->setEnabled(false);
    }
  }
  else
  {
    ui->crcInputDataTypeComboBox->setEnabled(false);
    ui->crcCalculatePushButton->setEnabled(true);
  }
}


void
MainWindow::on_crcFinderWidthValueComboBox_currentIndexChanged(const QString &arg1)
{
  bool ok;
  int  width = arg1.toInt(&ok, 10);

  if (ok)
  {
    m_crc_finder_tab.setWidthVal(static_cast<quint8>(width));
  }
}


void
MainWindow::on_crcFinderSearchNowPushButton_clicked()
{
  // confirm the stop requst if we are still in searching process
  if (  (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_PAUSED)
     || (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_WORKING))
  {
    crcFinderConfirmStopSearch();
    return;
  }
  else
  {
    // LOG_DEBUG("%s, m_crcSearchSolverState = %d", __FUNCTION__, m_crcFinderSolverState);
  }

  // check width is valid
  if (!crcFinderValidateWidthStr(ui->crcFinderWidthValueComboBox->currentText()))
  {
    return;
  }

  if (!crcFinderValidatePolyStr(ui->crcFinderPolyStartValueLineEdit->text(), 1, m_crc_finder_tab.widthVal()))
  {
    return;
  }

  if (!crcFinderValidatePolyStr(ui->crcFinderPolyEndValueLineEdit->text(), 0, m_crc_finder_tab.widthVal()))
  {
    return;
  }

  if (!crcFinderValidateInitFinalStr(ui->crcFinderInitValueLineEdit->text(), 1, m_crc_finder_tab.widthVal()))
  {
    return;
  }

  if (!crcFinderValidateInitFinalStr(ui->crcFinderXorOutValueLineEdit->text(), 0, m_crc_finder_tab.widthVal()))
  {
    return;
  }

  // adjust the start/end value in right order
  quint64 startval = m_crc_finder_tab.polyStartVal();
  quint64 endval   = m_crc_finder_tab.polyEndVal();

  if (startval > endval)
  {
    ui->crcFinderPolyEndValueLineEdit->setText(QString::number(startval, 16).toUpper());
    m_crc_finder_tab.setPolyEndVal(startval);

    ui->crcFinderPolyStartValueLineEdit->setText(QString::number(endval, 16).toUpper());
    m_crc_finder_tab.setPolyStartVal(endval);
  }

  // reform the input hex string
  quint8     width = m_crc_finder_tab.widthVal();
  QByteArray data1 = QByteArray::fromHex(ui->crcFinderInputData1PlainTextEdit->toPlainText().toStdString().c_str());
  m_crc_finder_tab.setData1Val(data1);

  QByteArray data2 = QByteArray::fromHex(ui->crcFinderInputData2PlainTextEdit->toPlainText().toStdString().c_str());
  m_crc_finder_tab.setData2Val(data2);

  QByteArray data3 = QByteArray::fromHex(ui->crcFinderInputData3PlainTextEdit->toPlainText().toStdString().c_str());
  m_crc_finder_tab.setData3Val(data3);

  int minbytes = (m_crc_finder_tab.widthVal() + CHAR_BIT - 1) / CHAR_BIT + 1;
  int l1       = data1.size();
  int l2       = data2.size();
  int l3       = data3.size();

  ui->crcFinderInputData1PlainTextEdit->setPlainText(data1.toHex(' ').toUpper());
  m_crc_finder_tab.setData1Val(data1);

  ui->crcFinderInputData2PlainTextEdit->setPlainText(data2.toHex(' ').toUpper());
  m_crc_finder_tab.setData1Val(data2);

  ui->crcFinderInputData3PlainTextEdit->setPlainText(data3.toHex(' ').toUpper());
  m_crc_finder_tab.setData1Val(data3);

  if (m_crc_finder_tab.searchPolyOnly())
  {
    if (  (l1 == 0)
       || (l2 == 0))
    {
      return;
    }

    // to search for a poly, need two data sets have same length
    if (  (l1 <= minbytes)
       || (l2 <= minbytes)
       || (l1 != l2))
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("No enough data for seaching CRC Algorithms:\n"
                                       "To search for polynominal, make sure both data sets:\n" "1. Have same length\n"
                                       "2. Have no less than %1 bytes").arg(minbytes)));
      return;
    }

    // check if data is valid
    if (  !crcFinderValidateInputData(data1, width, 1)
       || !crcFinderValidateInputData(data2, width, 2))
    {
      return;
    }

    if (!crcFinderValidateSameLenData(data1, data2, width, 1, 2))
    {
      return;
    }

    // it seems everything is ok now, clear previous results
    clearCrcFinderResultFields();

    // start the search process
    bool refin  = ui->crcFinderRefinCheckBox->isChecked() ? true : false;
    bool refout = ui->crcFinderRefoutCheckBox->isChecked() ? true : false;
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_WORKING;
    runCrcSearchPolyThreads(data1,
                            data2,
                            m_crc_finder_tab.widthVal(),
                            m_crc_finder_tab.polyStartVal(),
                            m_crc_finder_tab.polyEndVal(),
                            refin,
                            refout);
  }
  else
  {
    if (  (l1 == 0)
       || (l2 == 0)
       || (l3 == 0))
    {
      return;
    }

    if (  (  (l1 < minbytes)
          || (l2 < minbytes)
          || (l3 < minbytes))
       || !(  (  (l1 == l2)
              && (l1 != l3))
           || (  (l1 == l3)
              && (l1 != l2))
           || (  (l2 == l3)
              && (l2 != l1))))
    {
      QMessageBox::critical(this,
                            QCoreApplication::applicationName(),
                            QString(tr("No enough data for seaching CRC Algorithms!\n"
                                       "To search for polynominal and other parameters, please input:\n"
                                       "1. Two data sets have same length AND has no less than %1 bytes,\n"
                                       "2. The third one has different length and has no less than %1 bytes").arg(
                                      minbytes)));
      return;
    }

    // check if data is valid
    if (  !crcFinderValidateInputData(data1, width, 1)
       || !crcFinderValidateInputData(data2, width, 2)
       || !crcFinderValidateInputData(data3, width, 3))
    {
      return;
    }


    // start the search process
    bool refin  = ui->crcFinderRefinCheckBox->isChecked() ? true : false;
    bool refout = ui->crcFinderRefoutCheckBox->isChecked() ? true : false;
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_WORKING;

    if (l1 == l2)
    {
      if (!crcFinderValidateSameLenData(data1, data2, width, 1, 2))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data1,
                                data2,
                                data3,
                                m_crc_finder_tab.widthVal(),
                                m_crc_finder_tab.polyStartVal(),
                                m_crc_finder_tab.polyEndVal(),
                                m_crc_finder_tab.initVal(),
                                m_crc_finder_tab.xorVal(),
                                refin,
                                refout);
    }
    else if (l1 == l3)
    {
      if (!crcFinderValidateSameLenData(data1, data3, width, 1, 3))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data1,
                                data3,
                                data2,
                                m_crc_finder_tab.widthVal(),
                                m_crc_finder_tab.polyStartVal(),
                                m_crc_finder_tab.polyEndVal(),
                                m_crc_finder_tab.initVal(),
                                m_crc_finder_tab.xorVal(),
                                refin,
                                refout);
    }
    else if (l2 == l3)
    {
      if (!crcFinderValidateSameLenData(data2, data3, width, 2, 3))
      {
        return;
      }

      // it seems everything is ok now, clear previous results
      clearCrcFinderResultFields();
      runCrcSearchParamsThreads(data2,
                                data3,
                                data1,
                                m_crc_finder_tab.widthVal(),
                                m_crc_finder_tab.polyStartVal(),
                                m_crc_finder_tab.polyEndVal(),
                                m_crc_finder_tab.initVal(),
                                m_crc_finder_tab.xorVal(),
                                refin,
                                refout);
    }
  }
}


void
MainWindow::on_crcFinderSaveResultsPushButton_clicked()
{
  ui->crcFinderInputData1PlainTextEdit->clear();
  ui->crcFinderInputData2PlainTextEdit->clear();
  ui->crcFinderInputData3PlainTextEdit->clear();
  ui->crcFinderPolyStartValueLineEdit->clear();
  ui->crcFinderPolyEndValueLineEdit->clear();
  ui->crcFinderInitValueLineEdit->clear();
  ui->crcFinderXorOutValueLineEdit->clear();
}


void
MainWindow::on_crcFinderSearchPolyRadioButton_toggled(bool checked)
{
  if (checked)
  {
    ui->crcFinderInputData3PlainTextEdit->clear();
    // hide data3 input box and XorIn/XorOut field
    ui->crcFinderInputData3PlainTextEdit->hide();
    ui->crcFinderData3Line->hide();
    ui->crcFinderData3Label->hide();

    ui->crcFinderInitValueLineEdit->hide();
    ui->crcFinderInitValueLabel->hide();

    ui->crcFinderXorOutValueLineEdit->hide();
    ui->crcFinderXorOutValueLabel->hide();

    ui->crcFinderResultInitValueLineEdit->hide();
    ui->crcFinderResultInitValueLabel->hide();

    ui->crcFinderResultXorOutValueLineEdit->hide();
    ui->crcFinderResultXorOutValueLabel->hide();

    m_crc_finder_tab.setSearchPolyOnly(true);
  }
}


void
MainWindow::on_crcFinderSearchAllRadioButton_toggled(bool checked)
{
  if (checked)
  {
    // show data3 input box and XorIn/XorOut field
    ui->crcFinderInputData3PlainTextEdit->show();
    ui->crcFinderData3Line->show();
    ui->crcFinderData3Label->show();

    ui->crcFinderInitValueLabel->show();
    ui->crcFinderInitValueLineEdit->show();

    ui->crcFinderXorOutValueLineEdit->show();
    ui->crcFinderXorOutValueLabel->show();

    ui->crcFinderResultInitValueLineEdit->show();
    ui->crcFinderResultInitValueLabel->show();

    ui->crcFinderResultXorOutValueLineEdit->show();
    ui->crcFinderResultXorOutValueLabel->show();

    m_crc_finder_tab.setSearchPolyOnly(false);
  }
}


void
MainWindow::on_crcFinderSearchCompleted(int tag)
{
  // m_crcFinderMutex.tryLock();
  int mid   = tag & 0xFF;
  int total = tag >> 8;

  if (  (mid >= 0)
     && (mid < total))
  {
    m_crcFinderThreadsList[mid]->quit();
    m_crcFinderThreadsList[mid]->wait();

    m_crcFinderSearchTasksStatus &= (~(1 << mid));
    LOG_INFO("m_crcFinderSearchTasksStatus = 0x%x, my id = %d", m_crcFinderSearchTasksStatus, mid);

    if (m_crcFinderSearchTasksStatus == 0)
    {
      ui->crcFinderSearchNowPushButton->setText(tr("Search Now!"));

      if (m_crcFinderShowResultsDialog)
      {
        QString msg = QString(tr("Search Completed.\nFind %1 matched CRC model(s)")).arg(m_crcFinderResult.size());
        QMessageBox::information(this, QCoreApplication::applicationName(), msg);
      }

      m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_READY;
    }
  }
  else
  {
    LOG_ERROR("invalid tag: %x", tag);
  }

  // m_crcFinderMutex.unlock();
}


void
MainWindow::on_crcFinderSearchParamsDone(int tag)
{
}


void
MainWindow::on_crcFinderSearchPolyNewPoly(CrcParams param)
{
  LOG_INFO("%s: received signal poly: %llX,", __FUNCTION__, param.poly);

  for (int i = 0; i < m_crcFinderResult.size(); i++)
  {
    if (  (param.width == m_crcFinderResult[i].width)
       && (param.refin == m_crcFinderResult[i].refin)
       && (param.refout == m_crcFinderResult[i].refout)
       && (param.poly_h == m_crcFinderResult[i].poly_h)
       && (param.poly == m_crcFinderResult[i].poly))
    {
      return;
    }
  }

  m_crcFinderResult.push_back(param);
  ui->crcFinderResultComboBox->addItem(param.name);
  ui->crcFinderResultComboBox->setCurrentText(param.name);
}


void
MainWindow::on_crcFinderSearchParamsNewParam(CrcParams param)
{
  LOG_INFO("%s: received signal model.width: %d, model.poly: %llX", __FUNCTION__, param.width, param.poly);
}


void
MainWindow::on_crcTabs_currentChanged(int index)
{
  switch (index)
  {
    case 0:

      if (m_crcIsCalculating)
      {
        ui->statusBar->showMessage(tr("Calculating ...."));
      }
      else
      {
        ui->statusBar->showMessage(tr("Ready to calculate CRC"));
      }

      break;

    case 1:

      if (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_PAUSED)
      {
        ui->statusBar->showMessage(tr("The search process is paused."));
      }
      else if (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_READY)
      {
        ui->statusBar->showMessage(tr("Ready to search for CRC algorithm"));
      }
      else if (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_WORKING)
      {
        ui->statusBar->showMessage(tr("Searching CRC params, waiting for update ..."));
      }

      break;

    default:
      ui->statusBar->showMessage(tr("Ready"));
  }
}


void
MainWindow::crcFinderSearchThreadsFinished()
{
  QObject *obj = QObject::sender();
  QThread *t   = dynamic_cast<QThread *>(obj);

  t->quit();
  t->wait();
}


void
MainWindow::on_crcCalcShowStatusPushButton_clicked()
{
}


void
MainWindow::on_crcFinderShowStatusPushButton_clicked()
{
  CrcSolver *solver = m_crcSearchSolverList[0];
  QThread   *thread = m_crcFinderThreadsList[0];

  if (  thread
     && thread->isRunning()
     && solver
     && (  (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_PAUSED)
        || (m_crcFinderSolverState == CrcSolverState::kCRC_SOLVER_STATE_WORKING)))
  {
    WorkInProgressDialog *wipdialog = new (std::nothrow) WorkInProgressDialog(this);

    if (wipdialog)
    {
      wipdialog->setAttribute(Qt::WA_DeleteOnClose);
      wipdialog->setWindowTitle("Searching for polynominal");
      connect(solver,
              &CrcSolver::updateWipGuiInfo,
              wipdialog,
              &WorkInProgressDialog::on_updateGuiInfo,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipStopPushButtonClicked,
              this,
              &MainWindow::on_crcWipStopPushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipPausePushButtonClicked,
              this,
              &MainWindow::on_crcWipPausePushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog,
              &WorkInProgressDialog::wipBackgroundPushButtonClicked,
              this,
              &MainWindow::crcWipBackgroundPushButtonClicked,
              Qt::UniqueConnection);

      connect(wipdialog, &WorkInProgressDialog::wipStopPushButtonClicked, wipdialog, &WorkInProgressDialog::close);
      wipdialog->on_updateGuiInfo("Searching for polynonimal ...",
                                  "waitting for update",
                                  0.0,
                                  "00:00:00",
                                  "00:00:00",
                                  "00:00:00",
                                  m_crcFinderSolverState);
      wipdialog->showNormal();
      wipdialog->raise();
      wipdialog->activateWindow();
    }
  }
  else
  {
    QMessageBox::information(this,
                             QCoreApplication::applicationName(),
                             tr("There is no searching task running currently."));
    return;
  }
}


void
MainWindow::on_crcFinderResultComboBox_currentIndexChanged(const QString &arg1)
{
  for (int i = 0; i < m_crcFinderResult.size(); i++)
  {
    CrcParams param = m_crcFinderResult[i];

    if (param.name.contains(arg1, Qt::CaseInsensitive))
    {
      ui->crcFinderResultWidthValueLineEdit->setText(QString::number(param.width, 10));
      ui->crcFinderResultPolyValueLineEdit->setText(QString::number(param.poly, 16).toUpper());
      ui->crcFinderResultInitValueLineEdit->setText(QString::number(param.init, 16).toUpper());
      ui->crcFinderResultInitValueLineEdit->setText(QString::number(param.xorout, 16).toUpper());
      ui->crcFinderResultRefinValueLineEdit->setText(param.refin ? "True" : "False");
      ui->crcFinderResultRefoutValueLineEdit->setText(param.refout ? "True" : "False");
      return;
    }
  }
}


void
MainWindow::on_crcWipStopPushButtonClicked()
{
  for (int i = 0; i < m_crcFinderThreadsList.size(); i++)
  {
    if (m_crcFinderThreadsList[i]->isRunning())
    {
      m_crcFinderThreadsList[i]->requestInterruption();
    }
  }
}


void
MainWindow::on_crcWipPausePushButtonClicked(bool paused)
{
  if (paused)
  {
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_PAUSED;
  }
  else
  {
    m_crcFinderSolverState = CrcSolverState::kCRC_SOLVER_STATE_WORKING;
  }

  emit pauseCrcPolySearch(paused);
  LOG_INFO("emit pauseCrcPolySearch(%d)", paused);
}


void
MainWindow::crcWipBackgroundPushButtonClicked()
{
}
