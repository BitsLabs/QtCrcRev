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
  , ui_(new Ui::MainWindow)
  , m_crcIsCalculating(false)
  , m_crcFinderSolverState(CrcSolverState::kCRC_SOLVER_STATE_READY)
  , m_crcFinderShowResultsDialog(true)
{
  setWindowTitle(PRODUCT_PRODUCT_NAME);
  ui_->setupUi(this);
  setMinimumSize(QSize(kDEFAULT_MIN_WIDTH, kDEFAULT_MIN_HEIGHT));

  // obtain clipboard
  clipboard_ = QApplication::clipboard();

  // create progressBar gadgets
  // m_lookuptableWindow = new LookupTableWindow;
  // m_wipDialog         = new WorkInProgressDialog;

  // adjust the margions
#if 1
  ui_->stackedWidget->layout()->setContentsMargins(6, 6, 6, 6);
  ui_->topframe->layout()->setContentsMargins(2, 2, 2, 2);
  ui_->crcCmdFrame->layout()->setContentsMargins(2, 2, 2, 2);
  ui_->crcCalcTab->layout()->setContentsMargins(2, 2, 2, 2);
  ui_->pageCRC->layout()->setContentsMargins(2, 2, 2, 2);
#endif
  // show the crc frame first
  ui_->stackedWidget->setCurrentIndex(0);

  // enable the calculator as entrance tab
  ui_->crcTabs->setCurrentIndex(0);
  ui_->statusBar->showMessage(tr("Ready to calculate CRC"));

  // restore previous settings
  readSettings();

  // setup hex input filter
  ui_->crcCalcParamPolyValueLineEdit->setValidator(&constants::kHex128Validator);
  ui_->paramInitValueLineEdit->setValidator(&constants::kHex128Validator);
  ui_->paramXorOutValueLineEdit->setValidator(&constants::kHex128Validator);


  // set crc calculator default options
  ui_->predefinedAlgorithmsRadioButton->setChecked(true);
  ui_->polyNormalRepRadioButton->setChecked(true);
  ui_->directInitRadioButton->setChecked(true);
  ui_->crcCalcInputFilePathLineEdit->setReadOnly(true);

  // let's use direct input first
  ui_->crcCalcDirectInputRadioButton->setChecked(true);
  ui_->crcCalcInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_ASCII_STRING]);
  ui_->crcCalcInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_STRING]);
  ui_->crcCalcInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_HEX_STRING]);

  if (crcCalcGetCurrentDataTypeOption() == CrcDataType::kDATATYPE_ASCII_STRING)
  {
    ui_->crcCalcInputPlainTextEdit->setPlainText("123456789");
  }
  else if (crcCalcGetCurrentDataTypeOption() == CrcDataType::kDATATYPE_HEX_STRING)
  {
    QByteArray ba = QByteArray("123456789");
    ui_->crcCalcInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
  }

  // set the textedit font as monotype font
  ui_->crcCalcInputPlainTextEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  // ui->crcCalcResultLineEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  ui_->algorithmsComboBox->clear();

  // set the crc result lineedit to be readonly.
  ui_->crcCalcResultLineEdit->setReadOnly(true);

  registerDataType();
  setupTooltips();
  // createActions();
  // createMenus();
  setupToolButtons();

  // setup connections
  crcCalcSolver_ = new (std::nothrow) CrcSolver;

  if (crcCalcSolver_)
  {
    connect(crcCalcSolver_,
            &CrcSolver::openFileWriteFailedSig,
            this,
            &MainWindow::on_openFileWriteFailed,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::openFileReadFailedSig,
            this,
            &MainWindow::on_openFileReadFailed,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::crcCalculationDoneSig,
            this,
            &MainWindow::on_crcCalculationDone,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::progressBarUpdatedSig,
            this,
            &MainWindow::on_progressUpdated,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::crcDataUpdateSig,
            this,
            &MainWindow::on_updateDirectInputPlainTextEditContent,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::updateProcessedBytesSig,
            this,
            &MainWindow::on_updateBytesProcessed,
            Qt::UniqueConnection);
    connect(crcCalcSolver_,
            &CrcSolver::memoryAllocationFailedSig,
            this,
            &MainWindow::on_memoryAllocationFailure,
            Qt::UniqueConnection);
    connect(this,
            &MainWindow::startCrcCalculationSig,
            crcCalcSolver_,
            &CrcSolver::on_startCrcCalculation,
            Qt::UniqueConnection);
#if 1
    connect(this,
            &MainWindow::crcCalcUpdatePreviewText,
            this,
            &MainWindow::on_crcCalcUpdatePreviewText,
            Qt::UniqueConnection);
#endif
  }
  else
  {
    LOG_ERROR("Memory allocation failed for CrcSolver");
    QCoreApplication::exit(-1);
  }

  // install event filter
  ui_->crcCalcInputPlainTextEdit->installEventFilter(this);
  ui_->crcCalcInputFilePathLineEdit->installEventFilter(this);


  // crc finder input filter
  ui_->crcFinderPolyStartValueLineEdit->setValidator(&constants::kHex64Validator);
  ui_->crcFinderPolyEndValueLineEdit->setValidator(&constants::kHex64Validator);
  ui_->crcFinderInitValueLineEdit->setValidator(&constants::kHex64Validator);
  ui_->crcFinderXorOutValueLineEdit->setValidator(&constants::kHex64Validator);

  ui_->crcFinderSearchPolyRadioButton->setChecked(true);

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
      m_crcFinderSolverList.push_back(solver);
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
  if (crcCalcSolver_)
  {
    crcCalcSolver_->disconnect();
    delete crcCalcSolver_;
    crcCalcSolver_ = nullptr;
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

  while (!m_crcFinderSolverList.isEmpty())
  {
    delete m_crcFinderSolverList.takeFirst();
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

  if (m_crcCalcThread.isRunning())
  {
    m_crcCalcThread.requestInterruption();
    QThread::usleep(100);
    m_crcCalcThread.quit();
    m_crcCalcThread.wait();
  }

  delete ui_;
  // delete m_lookuptableWindow;
  // delete m_wipDialog;
}


void
MainWindow::changeEvent(QEvent *e)
{
  switch (e->type())
  {
    case QEvent::LanguageChange:
      ui_->retranslateUi(this);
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

  ui_->algorithmsComboBox->clear();
  crcCalcTab_.setAlgorithmsMap(algorithsmmap);

  for (auto item : crcCalcTab_.getAlgorithms())
  {
    ui_->algorithmsComboBox->addItem(item.name);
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

        CrcSolver *solver = m_crcFinderSolverList[i];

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
} // MainWindow::closeEvent


bool
MainWindow::eventFilter(QObject *obj, QEvent *ev)
{
  if (obj == ui_->crcCalcInputPlainTextEdit)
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
  else if (obj == ui_->crcCalcInputFilePathLineEdit)
  {
    if (ev->type() == QEvent::FocusIn)
    {
      ui_->crcCalcInputFromFileRadioButton->setEnabled(true);
      ui_->crcCalcInputFromFileRadioButton->setChecked(true);
    }
  }

  return QMainWindow::eventFilter(obj, ev);
} // MainWindow::eventFilter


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
  crcCalcTab_.setPreviewData(data);
  // pushHexDumpQByteArrayOnThread(data);
  ui_->crcCalcHexViewCheckBox->setChecked(true);
  ui_->crcCalcInputPlainTextEdit->setReadOnly(true);
}


void
MainWindow::on_updateBytesProcessed(quint64 processed, quint64 total)
{
  QString totalstr      = QString::number(total);
  QString processedstr  = QString("%1").arg(processed, totalstr.size(), 10, QChar(' '));
  double  percentage    = double(processed / double(total) * 100);
  QString percentagestr = QString("%1%").arg(percentage, 5, 'f', 2, QChar(' '));
  QString text = "Processed " + processedstr + " bytes, total " +
                 QString::number(total, 10) + " bytes (" + percentagestr + ")";

  ui_->crcCalcResultLineEdit->setText(text);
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
  Q_UNUSED(progress)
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
    crcCalcTab_.setInputFileName(fileName);
    ui_->crcCalcInputFromFileRadioButton->setChecked(true);
    ui_->crcCalcInputFilePathLineEdit->setText(fileName);
    setCurrentFile(fileName);
  }
}


void
MainWindow::createActions()
{
  openAct_ = new QAction(tr("&Open file..."), this);
  openAct_->setShortcuts(QKeySequence::Open);
  openAct_->setStatusTip(tr("Open an existing file"));
  connect(openAct_, &QAction::triggered, this, &MainWindow::on_openFileMenu);

  for (auto i = 0; i < kMAX_RECENT_FILES; ++i)
  {
    m_recentFileActs[i] = new QAction(this);
    m_recentFileActs[i]->setVisible(false);
    connect(m_recentFileActs[i], &QAction::triggered, this, &MainWindow::on_openRecentFileMenu);
  }

  exitAct_ = new QAction(tr("E&xit"), this);
  exitAct_->setShortcuts(QKeySequence::Quit);
  exitAct_->setStatusTip(tr("Exit the application"));
  connect(exitAct_, &QAction::triggered, qApp, &QApplication::closeAllWindows);

  aboutAct_ = new QAction(tr("&About"), this);
  aboutAct_->setStatusTip(tr("Show the application's copyright and other information"));
  connect(aboutAct_, &QAction::triggered, this, &MainWindow::on_aboutMenu);
} // MainWindow::createActions


void
MainWindow::createMenus()
{
  fileMenu_ = menuBar()->addMenu(tr("&File"));
  fileMenu_->addAction(openAct_);
  separatorAct_ = fileMenu_->addSeparator();

  for (auto i = 0; i < kMAX_RECENT_FILES; ++i)
  {
    fileMenu_->addAction(m_recentFileActs[i]);
  }

  fileMenu_->addSeparator();
  fileMenu_->addAction(exitAct_);
  updateRecentFileActions();

  menuBar()->addSeparator();
  helpMenu_ = menuBar()->addMenu(tr("&Help"));
  helpMenu_->addAction(aboutAct_);
}


void
MainWindow::setCurrentFile(const QString &filename)
{
  crcCalcTab_.setInputFileName(filename);
  setWindowFilePath(filename);

  QStringList files = g_appSettings.value(KEY_RECENT_FILES_LIST).toStringList();

  files.removeAll(filename);
  files.prepend(filename);

  while (files.size() > kMAX_RECENT_FILES)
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
} // MainWindow::setCurrentFile


void
MainWindow::updateRecentFileActions()
{
  QStringList files = g_appSettings.value(KEY_RECENT_FILES_LIST).toStringList();
  int         numRecentFiles = qMin(files.size(), static_cast<int>(kMAX_RECENT_FILES));

  for (auto i = 0; i < numRecentFiles; ++i)
  {
    QString text = tr("&%1 %2").arg(i + 1).arg(strippedName(files[i]));
    m_recentFileActs[i]->setText(text);
    m_recentFileActs[i]->setData(files[i]);
    m_recentFileActs[i]->setVisible(true);
  }

  for (auto j = numRecentFiles; j < kMAX_RECENT_FILES; ++j)
  {
    m_recentFileActs[j]->setVisible(false);
  }

  separatorAct_->setVisible(numRecentFiles > 0);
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
      crcCalcTab_.setInputFileName(fileName);
      ui_->crcCalcInputFromFileRadioButton->setChecked(true);
      ui_->crcCalcInputFilePathLineEdit->setText(fileName);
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
MainWindow::on_crcToolButton_clicked()
{
  ui_->stackedWidget->setCurrentIndex(0);
  ui_->crcToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui_->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui_->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_hashToolButton_clicked()
{
  ui_->stackedWidget->setCurrentIndex(1);
  ui_->hashToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui_->crcToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui_->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
}


void
MainWindow::on_utilsToolButton_clicked()
{
  ui_->stackedWidget->setCurrentIndex(2);
  ui_->utilsToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui_->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui_->crcToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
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

    if (rect.width() >= kDEFAULT_MIN_WIDTH)
    {
      np.setX(rect.x() + (rect.width() - kDEFAULT_MIN_WIDTH) / 2);
    }
    else
    {
      np.setX(rect.x());
    }

    if (rect.height() >= kDEFAULT_MIN_HEIGHT)
    {
      np.setY(rect.y() + (rect.height() - kDEFAULT_MIN_HEIGHT) / 2);
    }
    else
    {
      np.setY(rect.y());
    }

    move(np);
  }
} // MainWindow::rePosition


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
  resize(g_appSettings.value(KEY_MAIN_WINDOW_SIZE, QSize(kDEFAULT_MIN_WIDTH, kDEFAULT_MIN_HEIGHT)).toSize());
  g_appSettings.value(KEY_MAIN_WINDOW_FULLSCREEN, QVariant(0)).toBool() ? showFullScreen() : showNormal();
}


void
MainWindow::setupTooltips()
{
  ui_->polyNormalRepRadioButton->setToolTip(TIPS_NORMAL_POLYNOMIMAL);
  ui_->polyNormalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyReversedRepRadioButton->setToolTip(TIPS_REVERSED_POLYNOMIAL);
  ui_->polyReversedRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyReciprocalRepRadioButton->setToolTip(TIPS_RECIPROCAL_POLYNOMIAL);
  ui_->polyReciprocalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyKoopmanRepRadioButton->setToolTip(TIPS_KOOPMAN_POLYNOMIAL);
  ui_->polyKoopmanRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->crcCalcExportToFilePushButton->setToolTip(tr("Export result to file"));
  ui_->crcCalcExportToFilePushButton->setToolTipDuration(TIPS_DURATION_MS);
}


void
MainWindow::setupToolButtons()
{
  // setup the top selectors
  ui_->crcToolButton->setIconSize(QSize(64, 64));
  ui_->hashToolButton->setIconSize(QSize(64, 64));
  ui_->utilsToolButton->setIconSize(QSize(64, 64));

  ui_->crcToolButton->setIcon(QIcon(":/image/crc_app_64.png"));
  ui_->hashToolButton->setIcon(QIcon(":/image/encry_app_64.png"));
  ui_->utilsToolButton->setIcon(QIcon(":/image/utils_app_64.png"));

  ui_->crcToolButton->setStyleSheet(QBUTTON_W_BACKGROUND_COLOR);
  ui_->crcToolButton->setText("CRC");
  ui_->crcToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui_->hashToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui_->hashToolButton->setText("Encryption");
  ui_->hashToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);

  ui_->utilsToolButton->setStyleSheet(QBUTTON_WO_BACKGROUND_COLOR);
  ui_->utilsToolButton->setText("Utilities");
  ui_->utilsToolButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
} // MainWindow::setupToolButtons


void
MainWindow::registerDataType()
{
  // register InputDataType for signal/slot use
  qRegisterMetaType<CrcDataType>("InputDataType");
  qRegisterMetaType<CrcParams>("CRCParams");
  qRegisterMetaType<quint64>("quint64");
  qRegisterMetaType<QByteArray>("QByteArray");
}

