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
  void crcCalcUpdateFilePreview(const QString     &filename,
                                const CrcDataType type,
                                const bool        hexview,
                                const bool        ignorews);
  void runCrcCalculationThread(const CrcParams   &model,
                               const QString     &filename,
                               const CrcDataType filetype,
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
  CrcPolyRepr getCurrentSelectedPolyRep() const;
  bool        isCurrentGuiInitDirect() const;
  CrcDataType crcCalcGetCurrentDataTypeOption() const;
  bool        textFileHasMultipleLines(const QString &fileName);
  QString     getFileMimeType(const QString &fileName);
  QByteArray  getTxtFilePreview(const QString &filename, const qint64 requestsize, const bool ignoreCRLF);
  QByteArray  getHexStringFilePreview(const QString &filename, const qint64 requestsize);
  QByteArray  getBinrayFilePreview(const QString &filename, const qint64 requestsize);
  void        setPolyRepRadioButtonChecked(CrcPolyRepr rep);
  void        setCrcCalcInitRadioButtonChecked(bool direct);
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
  void       clearCrcFinderResultFields();
  bool       crcFinderValidateInputData(QByteArray &data, const int &width, const int &dataid);
  bool       crcFinderValidateWidthStr(const QString &widthstr);
  void       crcFinderConfirmStopSearch();
  bool       crcFinderValidatePolyStr(const QString &polystr, bool start, int width);
  bool       crcFinderValidateInitFinalStr(const QString &str, bool init, int width);
  bool       crcFinderValidateSameLenData(QByteArray &data1, QByteArray &data2, int width, int id1, int id2);
  void       crcCalcUpdateInputDataCombox(const bool isFileInput);
  QByteArray processCrcCalcDirectInputText();
public slots:
  void       on_openFileReadFailed(const QString &filename, const QString &error, const QString &extra);
  void       on_openFileWriteFailed(const QString &filename, const QString &error, const QString &extra);
  void       on_testsignale();
  void       on_updateDirectInputPlainTextEditContent(const QByteArray &data);
  void       on_updateBytesProcessed(quint64 processed, quint64 total);
  void       on_memoryAllocationFailure(std::size_t requestsize);
  void       on_updateStatusBarMessage(const QString &message, const int timeout);
  void       crcFinderSearchThreadsFinished();
private slots:
  void       on_crcCalcResetPushButton_clicked();
  void       on_crcCalcCalculatePushButton_clicked();
  void       on_predefinedAlgorithmsRadioButton_toggled(bool checked);
  void       on_polyNormalRepRadioButton_clicked(bool checked);
  void       on_polyReciprocalRepRadioButton_clicked(bool checked);
  void       on_polyReversedRepRadioButton_clicked(bool checked);
  void       on_polyKoopmanRepRadioButton_clicked(bool checked);
  void       on_algorithmsComboBox_currentIndexChanged(const int index);
  void       on_customAlgorithmRadioButton_toggled(bool checked);
  void       on_nondirectInitRadioButton_clicked(bool checked);
  void       on_directInitRadioButton_clicked(bool checked);
  void       on_crcCalcOpenFilePushButton_clicked();
  void       on_crcCalculationDone(const uint128_t &result,
                                   std::size_t     totalsize,
                                   std::size_t     processed,
                                   bool            cancelled);
  void on_crcCpToClpBtn_clicked();

  // void on_crcmodelInfoCTabChanged(const CrcParams &crcmodel);
  void on_progressUpdated(const int progress);
  void on_openFileMenu();
  void on_openRecentFileMenu();
  void on_aboutMenu();
  void on_crcCalcSaveResultPushButton_clicked();
  void on_crcToolButton_clicked();
  void on_hashToolButton_clicked();
  void on_utilsToolButton_clicked();
  void on_crcCalcInputDataComboBox_currentIndexChanged(int index);
  void on_paramRefinCheckBox_toggled(bool checked);
  void on_paramRefoutCheckBox_toggled(bool checked);
  void on_crcGenerateSourceCodePushButton_clicked();
  void on_crcCalcHexViewCheckBox_clicked(bool checked);
  void on_crcCalcInputPlainTextEdit_textChanged();
  void on_crcFinderWidthValueComboBox_currentIndexChanged(const QString &arg1);
  void on_crcFinderStartPushButton_clicked();
  void on_crcFinderSaveResultsPushButton_clicked();
  void on_crcFinderSearchPolyRadioButton_toggled(bool checked);
  void on_crcFinderSearchAllRadioButton_toggled(bool checked);
  void on_crcFinderSearchCompleted(int tag);
  void on_crcFinderSearchParamsDone(int tag);
  void on_crcFinderSearchPolyNewPoly(CrcParams param);
  void on_crcFinderSearchParamsNewParam(CrcParams param);
  void on_crcTabs_currentChanged(int index);
  void on_crcFinderShowStatusPushButton_clicked();
  void on_crcFinderResultComboBox_currentIndexChanged(const QString &arg1);
  void on_crcWipStopPushButtonClicked();
  void on_crcWipPausePushButtonClicked(bool paused);
  void crcWipBackgroundPushButtonClicked();
  void on_crcCalcResultNumSysComboBox_currentIndexChanged(const QString &arg1);
  void on_crcCalcUpdatePreviewText(CrcDataType datatype, bool fromfile);
  void on_crcCalcInputFromFileRadioButton_toggled(bool checked);
  void on_crcCalcDirectInputRadioButton_toggled(bool checked);
  void on_crcCalcRemoveLineEndingsCheckBox_clicked(bool checked);
  void on_crcFinderResetPushButton_clicked();
  void on_crcCalcParamWidthValueLineEdit_textChanged(const QString &arg1);
  void on_crcCalcParamPolyValueLineEdit_textChanged(const QString &arg1);
  void on_paramInitValueLineEdit_textChanged(const QString &arg1);
  void on_paramXorOutValueLineEdit_textChanged(const QString &arg1);
  void on_paramCheckValueLineEdit_textChanged(const QString &arg1);
  void on_crcCalcInputFilePathLineEdit_textChanged(const QString &arg1);
  void on_paramRefinCheckBox_stateChanged(int arg1);
  void on_paramRefoutCheckBox_stateChanged(int arg1);
  void on_crcFinderWidthValueComboBox_currentIndexChanged(int index);
  void on_crcFinderStopPushButton_clicked();

signals:
  void startCrcCalculationSig(const QString     &fileName,
                              const CrcDataType type,
                              const QByteArray  &bytes,
                              const std::size_t flag);
  void stopCrcCalculationSig();
  void startCrcSearchPolySig(const QByteArray &data1,
                             const QByteArray &data2,
                             const int        width,
                             const quint64    polystart,
                             const quint64    polyend,
                             const bool       refin,
                             const bool       refout,
                             const int        tag);
  void startCrcSearchParamsSig(const QByteArray &data1,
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
  void stopCrcPolySearchSig();
  void pauseCrcPolySearchSig(bool pause);
  void crcCalcUpdatePreviewText(CrcDataType datatype, bool fromfile);
private:
  Ui::MainWindow *ui_;
  QClipboard     *clipboard_;

  // crc solver
  CrcSolver          *crcCalcSolver_;
  QThread            crcCalcThread_;
  QList<QThread *>   crcFinderThreads_;
  QList<CrcParams>   crcFinderResults_;
  QList<CrcSolver *> crcFinderSolvers_;
  quint32            crcFinderThreadsStatus_;


  // menus
  QMenu   *fileMenu_;
  QMenu   *recentFilesMenu_;
  QMenu   *helpMenu_;
  QAction *openAct_;
  QAction *exitAct_;
  QAction *aboutAct_;
  QAction *separatorAct_;

  enum
  {
    kMAX_RECENT_FILES   = 5,
    kDEFAULT_MIN_WIDTH  = 800,
    kDEFAULT_MIN_HEIGHT = 840,
  };


  QAction *m_recentFileActs[kMAX_RECENT_FILES];

  // different tabs and state...
  CrcCalcTab     crcCalcTab_;
  CrcFinderTab   crcFinderTab_;
  bool m_crcFinderShowResultsDialog;
}; // class MainWindow
