/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it
 * under
 * the  terms  of the GNU General Public License as published by the Free
 * Software
 * Foundation,  either  version  3  of the License, or (at your option) any
 * later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
 * A
 * PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#pragma once


#include <QtGlobal>
#if QT_VERSION >= 0x050000
#include <QtWidgets/QMainWindow>
#else
#include <QtGui/QMainWindow>
#endif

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
#include "crclookuptabledialog.h"
#include "workinprogressdialog.h"
#include "crcsolver.h"
#include "crcworker.h"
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
  explicit MainWindow(QWidget *parent = nullptr);
// void updateCRCSolver(std::shared_ptr<CRCSolver> solver);
  bool updatePredefinedAlgorithms(const std::shared_ptr<QMap<QString, CrcParams>> &database);
  void resizeEvent(QResizeEvent *event);
  void moveEvent(QMoveEvent *event);
  void writeSettings();
  void readSettings();

  virtual ~MainWindow();
protected:
  void changeEvent(QEvent *e);
  void closeEvent(QCloseEvent *event);
  bool eventFilter(QObject *obj, QEvent *ev);

private:
  void pushHexDumpQByteArrayOnThread(const QByteArray &inData);
  void runCrcCalculationThread(const CrcParams   &model,
                               const QString     &filename,
                               const DataType    filetype,
                               const QByteArray  &data,
                               const std::size_t flag);
  void runCrcSearchPolyThreads(const QByteArray &data1,
                               const QByteArray &data2,
                               const int        width,
                               const quint64    polystart,
                               const quint64    polyend,
                               const bool       refin,
                               const bool       refout);
  void runCrcSearchParamsThreads(const QByteArray &data1,
                                 const QByteArray &data2,
                                 const QByteArray &data3,
                                 const int        width,
                                 const quint64    polystart,
                                 const quint64    polyend,
                                 const quint64    init,
                                 const quint64    xorout,
                                 const bool       refin,
                                 const bool       refout);

  void        createActions();
  void        createMenus();
  void        updateRecentFileActions();
  void        setCurrentFile(const QString &filename);
  QString     strippedName(const QString &fullfilename);
  QString     stringizingPoly(const quint64 &ah, const quint64 &al);
  bool        checkCRCParaErrors();
  bool        crcCalcWidthInputIsValid();
  bool        crcCalcPolyInputIsValid();
  bool        crcCalcInitInputIsValid();
  bool        crcCalcXorOutInputIsValid();
  bool        crcCalcValidateCheckValue();
  bool        crcCalcValidateInputFilename();
  void        rePosition();
  void        setupTooltips();
  void        setupToolButtons();
  void        registerDataType();
  void        crcCalcUpdateParamsGroupUI(const CrcParams &params);
  void        polyReprentationRadioButtonClicked(const CrcPolyRepr &rep);
  void        initValueTypeRadioButtonClicked(const bool &isdirect);
  CrcPolyRepr getCurrentGuiPolyRep() const;
  bool        isCurrentGuiInitDirect() const;
  DataType    getCurrentDataTypeOption() const;
  bool        textFileHasMultipleLines(const QString &fileName);
  QString     getFileMimeType(const QString &fileName);
  QByteArray  getFilePreviewContentBytes(QString &filename, DataType type, std::size_t requestsize);
  void        setPolyRepRadioButtonChecked(CrcPolyRepr rep);
  void        setInitRadioButtonChecked(bool direct);
  void        createCrcSearchThreads();
  void        destroyCrcSearchThreads();
  bool        sameDataDiffCrc(QByteArray &data1, QByteArray &data2, int width);
  bool        diffDataSameCrc(QByteArray &data1, QByteArray &data2, int width);
  void        searchPolyOnly(QByteArray &data1,
                             QByteArray &data2,
                             int        width,
                             quint64    startpoly,
                             quint64    endpoly,
                             bool       refin,
                             bool       refout);
  void searchCrcParams(QByteArray &data1,
                       QByteArray &data2,
                       QByteArray &data3,
                       int        width,
                       quint64    startpoly,
                       quint64    endpoly,
                       quint64    initval,
                       quint64    xorval,
                       bool       refin,
                       bool       refout);
  void clearCrcFinderResultFields();
  bool crcFinderValidateInputData(QByteArray &data, const int &width, const int &dataid);
  bool crcFinderValidateWidthStr(const QString &widthstr);
  void crcFinderConfirmStopSearch();
  bool crcFinderValidatePolyStr(const QString &polystr, bool start, int width);
  bool crcFinderValidateInitFinalStr(const QString &str, bool init, int width);
  bool crcFinderValidateSameLenData(QByteArray &data1, QByteArray &data2, int width, int id1, int id2);

public slots:
  void on_openFileReadFailed(const QString &filename, const QString &error, const QString &extra);
  void on_openFileWriteFailed(const QString &filename, const QString &error, const QString &extra);
  void on_testsignale();
  void on_updateDirectInputPlainTextEditContent(const QByteArray &data);
  void on_updateBytesProcessed(quint64 processed, quint64 total);
  void on_memoryAllocationFailure(std::size_t requestsize);
  void on_updateStatusBarMessage(const QString &message, const int timeout);
  void crcFinderSearchThreadsFinished();

private slots:
  void on_crcResetPushButton_clicked();
  void on_crcCalculatePushButton_clicked();
  void on_crcCalcShowLookupTablePushButton_clicked();
  void on_predefinedAlgorithmsRadioButton_toggled(bool checked);
  void on_crcInputFromFileRadioButton_toggled(bool checked);
  void on_polyNormalRepRadioButton_clicked(bool checked);
  void on_polyReciprocalRepRadioButton_clicked(bool checked);
  void on_polyReversedRepRadioButton_clicked(bool checked);
  void on_polyKoopmanRepRadioButton_clicked(bool checked);
  void on_algorithmsComboBox_currentIndexChanged(const int index);
  void on_customAlgorithmRadioButton_toggled(bool checked);
  void on_nondirectInitRadioButton_clicked(bool checked);
  void on_directInitRadioButton_clicked(bool checked);
  void on_crcCalcOpenFilePushButton_clicked();
  void on_crcDirectInputRadioButton_toggled(bool checked);
  void on_hexDumpQByteArrayDone(const QString &text);
  void on_crcCalculationDone(const uint128_t &result, std::size_t processed, bool cancelled);
  void on_crcCpToClpBtn_clicked();
  void on_crcmodelInfoCTabChanged(const CrcParams &crcmodel);
  void on_progressUpdated(const int progress);
  void on_openFileMenu();
  void on_openRecentFileMenu();
  void on_aboutMenu();
  void on_crcCalcExportToFilePushButton_clicked(bool checked);
  void on_crcToolButton_clicked();
  void on_hashToolButton_clicked();
  void on_utilsToolButton_clicked();
  void on_crcInputDataTypeComboBox_currentIndexChanged(int index);
  void on_paramRefinCheckBox_toggled(bool checked);
  void on_paramRefoutCheckBox_toggled(bool checked);
  void on_crcGenerateSourceCodePushButton_clicked();
  void on_hexViewCheckBox_clicked(bool checked);
  void on_directInputPlainTextEdit_textChanged();
  void on_hexViewCheckBox_toggled(bool checked);
  void on_crcFinderWidthValueComboBox_currentIndexChanged(const QString &arg1);
  void on_crcFinderSearchNowPushButton_clicked();
  void on_crcFinderSaveResultsPushButton_clicked();
  void on_crcFinderSearchPolyRadioButton_toggled(bool checked);
  void on_crcFinderSearchAllRadioButton_toggled(bool checked);
  void on_crcFinderSearchCompleted(int tag);
  void on_crcFinderSearchParamsDone(int tag);
  void on_crcFinderSearchPolyNewPoly(CrcParams param);
  void on_crcFinderSearchParamsNewParam(CrcParams param);
  void on_crcTabs_currentChanged(int index);
  void on_crcCalcShowStatusPushButton_clicked();
  void on_crcFinderShowStatusPushButton_clicked();
  void on_crcFinderResultComboBox_currentIndexChanged(const QString &arg1);
  void on_crcWipStopPushButtonClicked();
  void on_crcWipPausePushButtonClicked(bool paused);
  void crcWipBackgroundPushButtonClicked();

signals:
  void startHexDumpQBytesArray(const QByteArray &inData);
  void startFormatInputData(const QString &inData, DataType type);
  void startCrcCalculation(const QString &fileName, const DataType type, const QByteArray &bytes,
                           const std::size_t flag);
  void stopCrcCalculation();
  void startCrcSearchPoly(const QByteArray &data1,
                          const QByteArray &data2,
                          const int        width,
                          const quint64    polystart,
                          const quint64    polyend,
                          const bool       refin,
                          const bool       refout,
                          const int        tag);
  void startCrcSearchParams(const QByteArray &data1,
                            const QByteArray &data2,
                            const QByteArray &data3,
                            const int        width,
                            const quint64    polystart,
                            const quint64    polyend,
                            const quint64    init,
                            const quint64    xorout,
                            const bool       refin,
                            const bool       refout,
                            const int        tag);
  void stopCrcPolySearch();
  void pauseCrcPolySearch(bool pause);

private:
  // all the ui gadgets
  Ui::MainWindow *ui;
  // LookupTableWindow    *m_lookuptableWindow;
  // WorkInProgressDialog *m_wipDialog;
  // QProgressBar *m_progressBar;
  QClipboard *m_clipboard;
  // QLabel     *m_statusLabel;

  // crc solver
  CrcSolver          *m_crcCalculatorSolver;
  QThread            m_formatInputDataThread;
  QThread            m_hexDumpQByteArrayThread;
  QThread            m_crcCalculateThread;
  QList<QThread *>   m_crcFinderThreadsList;
  QList<CrcParams>   m_crcFinderResult;
  QList<CrcSolver *> m_crcSearchSolverList;
  quint32            m_crcFinderSearchTasksStatus;


  // menus
  QMenu   *m_fileMenu;
  QMenu   *m_recentFilesMenu;
  QMenu   *m_helpMenu;
  QAction *m_openAct;
  QAction *m_exitAct;
  QAction *m_aboutAct;
  QAction *m_separatorAct;

  enum
  {
    kMAXRECENTFILES    = 5,
    kDefaultMiniWidth  = 800,
    kDefaultMiniHeight = 840,
  };


  QAction *m_recentFileActs[kMAXRECENTFILES];

  // different tabs and state...
  CrcCalcTab     m_crc_calc_tab;
  CrcFinderTab   m_crc_finder_tab;
  bool           m_crcIsCalculating;
  CrcSolverState m_crcFinderSolverState;
  CrcSolverState m_crcCalcSolverState;
  bool           m_crcFinderShowResultsDialog;
};
