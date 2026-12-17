// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once


#include <QtGlobal>
#include <QMainWindow>

#include <memory>
#include <QSettings>
#include <QMimeType>
#include <QMap>
#include <QByteArray>
#include <QClipboard>
#include <QProgressBar>
#include <QList>
#include <QMutex>
#include <QLabel>
#include <stdint.h>

#include "crcsolver.h"
#include "crccalctab.h"
#include "crcfindertab.h"

// ----------------------------------------------------------------------------
// Global variable definitions (declared in header file with 'extern')
// ----------------------------------------------------------------------------
extern QSettings g_appSettings;

namespace Ui {
class MainWindow;
}
using uint128_t = boost::multiprecision::uint128_t;
class MainWindow : public QMainWindow
{
  Q_OBJECT

public:
  explicit MainWindow(QWidget* parent = nullptr);
  void resizeEvent(QResizeEvent* event);
  void moveEvent(QMoveEvent* event);
  void writeSettings() const;
  void readSettings();

  virtual ~MainWindow();

protected:
  void changeEvent(QEvent* e);
  void closeEvent(QCloseEvent* event);
  bool eventFilter(QObject* obj, QEvent*  ev);

private:
  bool cfFormatInputStrings();
  void cfAdjustPolyStartEnd();
  bool cfValidateInputData();

  void startFileInputCalculation();
  void startDirectInputCalculation();
  void setupCcConnections(const CrcCalcTab& cctab) const;
  void setupCfTabConnections(const CrcFinderTab& cftab) const;
  void setupCfWipConnections(const CrcFinderTab& cftab) const;
  void ccUpdateFilePreview(const QString& file_name, const CrcDataType type, const bool hexview);
  void runCrcCalculationThread(const CrcInputParams& params,
                               const QString&        file_name,
                               const CrcDataType     filetype,
                               const QByteArray&     data,
                               const std::size_t     flag);
  void        runCrcSearchPolyThreads(const CrcSearchParam& search_param);

  void        createActions();
  void        createMenus();
  void        updateRecentFileActions();
  void        setCurrentFile(const QString& file_name);
  QString     strippedName(const QString& fullfilename);
  bool        isCrcWidthInputValid();
  bool        ccInputParamsValidation();
  bool        isCrcPolyInputValid();
  bool        isCrcInitInputValid();
  bool        isCrcXorOutInputValid();
  bool        ccValidateInputFilename();
  void        rePosition();
  void        setupTooltips();
  void        registerDataType();
  void        ccUpdateParamsGroupUI(const CrcInputParams& params);
  void        polyRepresentationRadioButtonClicked(const CrcPolyRepr& rep);
  void        initValueTypeRadioButtonClicked(const bool& isdirect);
  CrcPolyRepr getCurrentSelectedPolyRep() const;
  CrcDataType ccGetCurrentDataTypeOption() const;
  bool        textFileHasMultipleLines(const QString& fileName);
  QString     getFileMimeType(const QString& fileName);
  QByteArray  getTxtFilePreview(const QString& file_name, const qint64 requestsize);
  QByteArray  getHexStringFilePreview(const QString& file_name, const qint64 requestsize) const;
  QByteArray  getBinaryFilePreview(const QString& file_name, const qint64 requestsize) const;
  void        setPolyRepRadioButtonChecked(CrcPolyRepr rep);
  void        setCrcCalcInitRadioButtonChecked(bool direct);
  void clearCrcFinderResultFields();

  bool cfValidateWidthStr(const QString& widthstr);
  bool cfValidatePolyStr(const QString& polystr, const bool start, const int width);
  void       ccUpdateInputDataComboBox(const bool isFileInput);
  QByteArray processCrcCalcDirectInputText();
  bool       checkCfInputParams();

public slots:
  void on_openFileReadFailed(const QString& file_name, const QString& error, const QString& extra);
  void on_openFileWriteFailed(const QString& file_name, const QString& error, const QString& extra);
  void on_updateBytesProcessed(quint64 processed, quint64 total);
  void on_updateStatusBarMessage(const QString& message, const int timeout);

private slots:
  void on_ccResetPushButton_clicked();
  void on_ccCalculatePushButton_clicked();
  void on_predefinedAlgorithmsRadioButton_toggled(bool checked);
  void on_polyNormalRepRadioButton_clicked(bool checked);
  void on_polyReciprocalRepRadioButton_clicked(bool checked);
  void on_polyReversedRepRadioButton_clicked(bool checked);
  void on_polyKoopmanRepRadioButton_clicked(bool checked);
  void on_algorithmsComboBox_currentIndexChanged(const int index);
  void on_customAlgorithmRadioButton_toggled(bool checked);
  void on_nondirectInitRadioButton_clicked(bool checked);
  void on_directInitRadioButton_clicked(bool checked);
  void on_ccOpenFilePushButton_clicked();
  void on_ccCalculateDone(const uint128_t& result, std::size_t totalsize, std::size_t processed, bool cancelled);
  void on_crcCpToClpBtn_clicked();
  void on_openFileMenu();
  void on_openRecentFileMenu();
  void on_aboutMenu();
  void on_ccSaveResultPushButton_clicked();
  void on_ccInputDataComboBox_currentIndexChanged(int index);
  void on_paramRefinCheckBox_toggled(bool checked);
  void on_paramRefoutCheckBox_toggled(bool checked);
  void on_crcGenerateSourceCodePushButton_clicked();
  void on_ccHexViewCheckBox_clicked(bool checked);
  void on_ccInputPlainTextEdit_textChanged();
  void on_ccResultNumSysComboBox_currentTextChanged(const QString& arg1);
  void on_cfStartPushButton_clicked();
  void on_cfSaveResultsPushButton_clicked();
  void on_cfSearchPolyNewPoly(CrcInputParams param, bool littleEndianCrc);
  void on_crcTabs_currentChanged(int index);
  void on_cfShowStatusPushButton_clicked();
  void on_crcWipStopPushButtonClicked();
  void on_crcWipPausePushButtonClicked(bool paused);
  void on_ccInputFromFileRadioButton_toggled(bool checked);
  void on_ccDirectInputRadioButton_toggled(bool checked);
  void on_cfResetPushButton_clicked();
  void on_ccParamWidthValueLineEdit_textChanged(const QString& arg1);
  void on_ccParamPolyValueLineEdit_textChanged(const QString& arg1);
  void on_paramInitValueLineEdit_textChanged(const QString& arg1);
  void on_paramXorOutValueLineEdit_textChanged(const QString& arg1);
  void on_paramCheckValueLineEdit_textChanged(const QString& arg1);
  void on_ccInputFilePathLineEdit_textChanged(const QString& arg1);
  void on_paramRefinCheckBox_stateChanged(int arg1);
  void on_paramRefoutCheckBox_stateChanged(int arg1);
  void on_cfWidthValueComboBox_currentIndexChanged(int index);
  void on_cfStopPushButton_clicked();
  void on_cfSearchThreadsFinished();
  void on_cfResultComboBox_currentIndexChanged(int index);

signals:
  // emitted when every CRC finder search thread has finished
  void cfSearchFinishedSig(int found, bool stopped);
  void pauseCrcPolySearchSig(bool pause);

private:
  enum
  {
    kMAX_RECENT_FILES   = 5,
    kDEFAULT_MIN_WIDTH  = 800,
    kDEFAULT_MIN_HEIGHT = 840,
  };


  Ui::MainWindow*       ui_;
  QClipboard*           clipboard_;
  QList<CrcInputParams> cfResults_;
  QList<bool>           cfResultsLittleEndian_;   // CRC byte order of each result
  QMenu*                fileMenu_;
  QMenu*                recentFilesMenu_;
  QMenu*                helpMenu_;
  QAction*              openAct_;
  QAction*              exitAct_;
  QAction*              aboutAct_;
  QAction*              separatorAct_;
  QAction*              m_recentFileActs[kMAX_RECENT_FILES];
  CrcCalcTab            ccTab_;
  CrcFinderTab          cfTab_;
  bool                  m_cfShowResultsDialog;
  bool                  cfPaused_ = false;          // CRC finder search is paused
  bool                  cfStopRequested_ = false;   // CRC finder search was stopped
}; // class MainWindow
