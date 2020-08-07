#pragma once


#include <QDialog>
#include "crcsolver.h"
namespace Ui {
class WorkInProgressDialog;
}
enum class wipDialogType
{
    kWIP_DIALOG_CRC_CALCULATER,
    kWIP_DIALOG_CRC_POLY_SEARCH
};


class WorkInProgressDialog : public QDialog
{
    Q_OBJECT
public:
    explicit WorkInProgressDialog(QWidget* parent = nullptr);
    ~WorkInProgressDialog();
    wipDialogType type() const;
    void          setType(const wipDialogType& type);
    bool          paused() const;
    void          setPaused(bool paused);
public slots:
    void          on_updateGuiInfo(const QString&       op,
                                   const QString&       extra,
                                   const double         percentage,
                                   const QString&       elapsed,
                                   const QString&       remain,
                                   const QString&       total,
                                   const CrcSolverState runningstate);
private slots:
    void on_wipBackgroundPushButton_clicked();
    void on_wipClosePushButton_clicked();
    void on_wipPausePushButton_clicked();
    void on_wipStopPushButton_clicked();
signals:
    void wipStopPushButtonClicked();
    void wipPausePushButtonClicked(bool pause);
    void wipBackgroundPushButtonClicked();
private:
    Ui::WorkInProgressDialog* wipUi_;
    wipDialogType type_;
    bool paused_;
}; // class WorkInProgressDialog
