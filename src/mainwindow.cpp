// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <memory>
#include <cstdint>
#include <algorithm>
#include <QWidget>
#include <QValidator>
#include <QRegularExpression>
#include <QMessageBox>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QEvent>
#include <QScreen>
#include <QSizePolicy>
#include <QDesktopServices>
#include <QBitArray>
#include <bitset>
#include "settingkeys.h"
#include "version.h"
#include "tooltips.h"

#include "constants.h"

// ----------------------------------------------------------------------------
// Global variable definitions (declared in header file with 'extern')
// ----------------------------------------------------------------------------
QSettings g_appSettings(PRODUCT_COMPANY_NAME, PRODUCT_PRODUCT_NAME);
using uint128_t = boost::multiprecision::uint128_t;

// -----------------------------------------------------------------------------
// class implementation
// -----------------------------------------------------------------------------
MainWindow::MainWindow(QWidget* parent)
  : QMainWindow(parent)
  , ui_(new Ui::MainWindow)
  , m_cfShowResultsDialog(true)
{
  ui_->setupUi(this);
  setWindowTitle(PRODUCT_PRODUCT_NAME);
  setMinimumSize(QSize(kDEFAULT_MIN_WIDTH, kDEFAULT_MIN_HEIGHT));

  // obtain clipboard
  clipboard_ = QApplication::clipboard();

  ui_->crcCmdFrame->layout()->setContentsMargins(2, 2, 2, 2);
  ui_->ccTab->layout()->setContentsMargins(2, 2, 2, 2);
  ui_->pageCRC->layout()->setContentsMargins(2, 2, 2, 2);
  // enable the calculator as entrance tab
  ui_->crcTabs->setCurrentIndex(0);
  ui_->statusBar->showMessage(tr("Ready to calculate CRC"));

  // restore previous settings
  readSettings();

  // setup hex input filter
  ui_->ccParamWidthValueLineEdit->setValidator(&constants::kNumberOnlyValidator);
  ui_->ccParamPolyValueLineEdit->setValidator(&constants::kHex128Validator);
  ui_->paramInitValueLineEdit->setValidator(&constants::kHex128Validator);
  ui_->paramXorOutValueLineEdit->setValidator(&constants::kHex128Validator);

  // set crc calculator default options
  ui_->predefinedAlgorithmsRadioButton->setChecked(true);
  ui_->polyNormalRepRadioButton->setChecked(true);
  ui_->directInitRadioButton->setChecked(true);
  ui_->ccInputFilePathLineEdit->setReadOnly(true);

  // let's use direct input first
  ui_->ccDirectInputRadioButton->setChecked(true);
  ui_->ccInputDataComboBox->clear();
  ui_->ccInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_ASCII_STRING]);
  ui_->ccInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_BINARY_STRING]);
  ui_->ccInputDataComboBox->addItem(constants::kInputDataTypeMap[CrcDataType::kDATATYPE_HEX_STRING]);

  if (ccGetCurrentDataTypeOption() == CrcDataType::kDATATYPE_ASCII_STRING)
  {
    ui_->ccInputPlainTextEdit->setPlainText("123456789");
  }
  else if (ccGetCurrentDataTypeOption() == CrcDataType::kDATATYPE_HEX_STRING)
  {
    QByteArray ba = QByteArray("123456789");
    ui_->ccInputPlainTextEdit->setPlainText(ba.toHex(' ').toUpper());
  }
  else
  {
    ui_->ccInputPlainTextEdit->setPlainText("");
  }

  // set the textedit font as monotype font
  ui_->ccInputPlainTextEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  ui_->algorithmsComboBox->clear();

  // set the crc result lineedit to be readonly.
  ui_->ccResultLineEdit->setReadOnly(true);

  registerDataType();
  setupTooltips();
  createActions();
  createMenus();

  // install event filter
  ui_->ccInputFilePathLineEdit->installEventFilter(this);

  // crc finder input filter
  ui_->cfPolyStartValueLineEdit->setValidator(&constants::kHex64Validator);
  ui_->cfPolyEndValueLineEdit->setValidator(&constants::kHex64Validator);

  setupCcConnections(ccTab_);
  setupCfTabConnections(cfTab_);
  setupCfWipConnections(cfTab_);

  for (const auto& preset : constants::kPredefinedCrcAlgorithms)
    ui_->algorithmsComboBox->addItem(preset.name);
  on_ccResetPushButton_clicked();
}


MainWindow::~MainWindow()
{
  delete ui_;
}


void
MainWindow::changeEvent(QEvent* e)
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


void
MainWindow::closeEvent(QCloseEvent* event)
{
  if ((ccTab_.thread()->isRunning()) || (cfTab_.threadsStatus() != 0))
  {
    QMessageBox::StandardButton resBtn =
      QMessageBox::question(this,
                            QCoreApplication::applicationName(),
                            tr("Tasks are still running. Stop them and exit?\n"),
                            QMessageBox::No | QMessageBox::Yes,
                            QMessageBox::No);

    if (resBtn != QMessageBox::Yes)
    {
      event->ignore();
      return;
    }
    else
    {
      m_cfShowResultsDialog = false;
      writeSettings();

      ccTab_.thread()->requestInterruption();
      ccTab_.thread()->quit();
      ccTab_.thread()->wait();

      // stop the CRC finder threads before the window (and its solvers) go away
      for (auto t : cfTab_.threads())
      {
        if (t && t->isRunning())
        {
          t->requestInterruption();
          t->quit();
          t->wait();
        }
      }

      event->accept();
      cfTab_.wipDialog()->close();
    }
  }
  else
  {
    writeSettings();
    event->accept();
  }
} // MainWindow::closeEvent


bool
MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
  if (obj == ui_->ccInputFilePathLineEdit)
  {
    if (ev->type() == QEvent::FocusIn)
    {
      ui_->ccInputFromFileRadioButton->setEnabled(true);
      ui_->ccInputFromFileRadioButton->setChecked(true);
    }
  }

  return QMainWindow::eventFilter(obj, ev);
} // MainWindow::eventFilter


void
MainWindow::on_openFileReadFailed(const QString& file_name, const QString& error, const QString& extra)
{
  QMessageBox::warning(this,
                       QCoreApplication::applicationName(),
                       QString(tr("Cannot open %1 for reading:\n%2\n%3")).arg(file_name).arg(error).arg(extra));
}


void
MainWindow::on_openFileWriteFailed(const QString& file_name, const QString& error, const QString& extra)
{
  QMessageBox::warning(this,
                       QCoreApplication::applicationName(),
                       QString(tr("Cannot open %1 for writing:\n%2\n%3")).arg(file_name).arg(error).arg(extra));
}


void
MainWindow::on_updateBytesProcessed(quint64 processed, quint64 total)
{
  QString totalstr = QString::number(total);
  QString processedstr = QString("%1").arg(processed, totalstr.size(), 10, QChar(' '));
  double percentage = double(processed / double(total) * 100);
  QString percentagestr = QString("%1%").arg(percentage, 5, 'f', 2, QChar(' '));
  QString text = "Processing " + processedstr + " bytes, total " +
                 QString::number(total, 10) + " bytes (" + percentagestr + ")";

  // ui_->ccResultLineEdit->setText(text);
  statusBar()->showMessage(text);
}


void
MainWindow::on_updateStatusBarMessage(const QString& message, const int timeout)
{
  statusBar()->showMessage(message, timeout);
}


void
MainWindow::on_openFileMenu()
{
  QString fileName = QFileDialog::getOpenFileName(this);

  if (!fileName.isEmpty())
  {
    ui_->crcTabs->setCurrentIndex(0);
    ui_->ccInputFromFileRadioButton->setChecked(true);
    ui_->ccInputFilePathLineEdit->setText(fileName);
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
MainWindow::setCurrentFile(const QString& file_name)
{
  ccTab_.setInputFileName(file_name);
  setWindowFilePath(file_name);

  QStringList files = g_appSettings.value(KEY_RECENT_FILES_LIST).toStringList();

  files.removeAll(file_name);
  files.prepend(file_name);

  while (files.size() > kMAX_RECENT_FILES)
  {
    files.removeLast();
  }

  g_appSettings.setValue(KEY_RECENT_FILES_LIST, files);


  foreach(QWidget * widget, QApplication::topLevelWidgets())
  {
    MainWindow* mainWin = qobject_cast<MainWindow*>(widget);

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
  int numRecentFiles = qMin(files.size(), static_cast<int>(kMAX_RECENT_FILES));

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
MainWindow::strippedName(const QString& fullfilename)
{
  return QFileInfo(fullfilename).fileName();
}


void
MainWindow::on_openRecentFileMenu()
{
  QAction* action = qobject_cast<QAction*>(sender());

  if (action)
  {
    QString fileName = action->data().toString();

    if (!fileName.isEmpty())
    {
      ui_->crcTabs->setCurrentIndex(0);
      ui_->ccInputFromFileRadioButton->setChecked(true);
      ui_->ccInputFilePathLineEdit->setText(fileName);
      setCurrentFile(fileName);
    }
  }
}


void
MainWindow::on_aboutMenu()
{
  QMessageBox::information(this, QCoreApplication::applicationName(), tr("QtCrcRev %1\nCopyright © BitsLabs LLC\nGNU Affero General Public License v3 or later").arg(PRODUCT_VERSION_FULL_STR));
}


void
MainWindow::resizeEvent(QResizeEvent* event)
{
  QMainWindow::resizeEvent(event);
}


void
MainWindow::moveEvent(QMoveEvent* event)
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
  auto desktop = QApplication::primaryScreen();

  if (desktop)
  {
    QPoint np;
    QRect rect = desktop->availableGeometry();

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
MainWindow::writeSettings() const
{
  g_appSettings.setValue(KEY_MAIN_WINDOW_SIZE, size());
  g_appSettings.setValue(KEY_MAIN_WINDOW_POS, pos());
  g_appSettings.setValue(KEY_MAIN_WINDOW_FULLSCREEN, isFullScreen());
}


void
MainWindow::readSettings()
{
  QPoint pos = g_appSettings.value(KEY_MAIN_WINDOW_POS).toPoint();

  ((pos.x() == 0) && (pos.y() == 0)) ? rePosition() : move(pos);
  resize(g_appSettings.value(KEY_MAIN_WINDOW_SIZE, QSize(kDEFAULT_MIN_WIDTH, kDEFAULT_MIN_HEIGHT)).toSize());
  g_appSettings.value(KEY_MAIN_WINDOW_FULLSCREEN, QVariant(0)).toBool() ? showFullScreen() : showNormal();
}


void
MainWindow::setupTooltips()
{
  ui_->polyNormalRepRadioButton->setToolTip(TIPS_NORMAL_POLYNOMIAL);
  ui_->polyNormalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyReversedRepRadioButton->setToolTip(TIPS_REVERSED_POLYNOMIAL);
  ui_->polyReversedRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyReciprocalRepRadioButton->setToolTip(TIPS_RECIPROCAL_POLYNOMIAL);
  ui_->polyReciprocalRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->polyKoopmanRepRadioButton->setToolTip(TIPS_KOOPMAN_POLYNOMIAL);
  ui_->polyKoopmanRepRadioButton->setToolTipDuration(TIPS_DURATION_MS);

  ui_->ccSaveResultPushButton->setToolTip(tr("Export result to file"));
  ui_->ccSaveResultPushButton->setToolTipDuration(TIPS_DURATION_MS);
}


void
MainWindow::registerDataType()
{
  qRegisterMetaType<uint128_t>("uint128_t");
  qRegisterMetaType<std::size_t>("std::size_t");
  qRegisterMetaType<CrcSolverState>("CrcSolverState");
  qRegisterMetaType<CrcDataType>("InputDataType");
  qRegisterMetaType<CrcInputParams>("CRCParams");
  qRegisterMetaType<quint64>("quint64");
  qRegisterMetaType<QByteArray>("QByteArray");
}


void
MainWindow::setupCcConnections(const CrcCalcTab& cctab) const
{
  connect(cctab.thread(), &QThread::started, cctab.solver(), &CrcSolver::on_crcCalculateThreadStarted);
  connect(cctab.solver(), &CrcSolver::crcCalThreadFinishedSig, cctab.thread(), &QThread::quit, Qt::DirectConnection);

  connect(cctab.solver(),
          &CrcSolver::openFileWriteFailedSig,
          this,
          &MainWindow::on_openFileWriteFailed,
          Qt::UniqueConnection);
  connect(cctab.solver(),
          &CrcSolver::openFileReadFailedSig,
          this,
          &MainWindow::on_openFileReadFailed,
          Qt::UniqueConnection);
  connect(cctab.solver(), &CrcSolver::ccCalculateDoneSig, this, &MainWindow::on_ccCalculateDone, Qt::UniqueConnection);
  connect(cctab.solver(),
          &CrcSolver::updateProcessedBytesSig,
          this,
          &MainWindow::on_updateBytesProcessed,
          Qt::UniqueConnection);
}


void
MainWindow::setupCfTabConnections(const CrcFinderTab& cftab) const
{
  auto solverPtr = cftab.solvers()[0];

  if (solverPtr)
  {
    connect(solverPtr,
            &CrcSolver::updateMainWindowStatusBarMsgSig,
            this,
            &MainWindow::on_updateStatusBarMessage,
            Qt::UniqueConnection);
  }
}


void
MainWindow::setupCfWipConnections(const CrcFinderTab& cftab) const
{
  auto wip = cftab.wipDialog();
  auto solver = cftab.solvers()[0];

  if (wip)
  {
    wip->setWindowTitle("Searching for polynomial");
    connect(solver, &CrcSolver::updateWipGuiInfoSig, wip, &WipDialog::on_updateGuiInfo, Qt::UniqueConnection);

    connect(wip,
            &WipDialog::wipStopPushButtonClicked,
            this,
            &MainWindow::on_crcWipStopPushButtonClicked,
            Qt::UniqueConnection);

    connect(wip,
            &WipDialog::wipPausePushButtonClicked,
            this,
            &MainWindow::on_crcWipPausePushButtonClicked,
            Qt::UniqueConnection);


    connect(wip, &WipDialog::wipStopPushButtonClicked, wip, &WipDialog::close);
    wip->on_updateGuiInfo("Searching for polynomial ...",
                          "waiting for update",
                          0.0,
                          "00:00:00",
                          "00:00:00",
                          "00:00:00",
                          solver->state());
  }
} // MainWindow::setupCfConnections
