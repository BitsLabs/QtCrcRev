#pragma once


#include <QDialog>
#include <QEvent>
#include <QCloseEvent>
#include "crcsolver.h"

namespace Ui {
class WipDialog;
}
enum class wipDialogType
{
    kWIP_DIALOG_CRC_CALCULATER,
    kWIP_DIALOG_CRC_POLY_SEARCH
};


class WipDialog : public QDialog
{
    Q_OBJECT
public:
    explicit WipDialog(QWidget* parent = nullptr);
    ~WipDialog();
    wipDialogType type() const;
    void          setType(const wipDialogType& type);
    bool          paused() const;
    void          setPaused(bool paused);
    Ui::WipDialog *wipUi() const;

protected:
    void          closeEvent(QCloseEvent* e);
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
    Ui::WipDialog* wipUi_;
    wipDialogType  type_;
    bool paused_;
}; // class WipDialog
