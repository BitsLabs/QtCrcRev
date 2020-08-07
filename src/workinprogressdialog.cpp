#include <QMessageBox>
#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"
#include "logger.h"
#include "crcsolver.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget* parent)
    : QDialog(parent, Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint)
    , wipUi_(new Ui::WorkInProgressDialog)
    , paused_(false)
{
    wipUi_->setupUi(this);
    connect(wipUi_->wipClosePushButton, &QPushButton::clicked, this, &WorkInProgressDialog::close);
}


WorkInProgressDialog::~WorkInProgressDialog()
{
    delete wipUi_;
}


void
WorkInProgressDialog::on_updateGuiInfo(const QString&       op,
                                       const QString&       extra,
                                       const double         percentage,
                                       const QString&       elapsed,
                                       const QString&       remain,
                                       const QString&       total,
                                       const CrcSolverState runningstate)
{
    wipUi_->wipOpNameLabel->setText(op);
    wipUi_->wipExtraInfoLabel->setText(extra);
    wipUi_->wipProgressBar->setValue(static_cast<int>(percentage));
    wipUi_->wipPercentageLabel->setText(QString::number(percentage, 'f', 2) + "%");
    wipUi_->wipElapsedTimeLabel->setText(elapsed);
    wipUi_->wipRemainTimeLabel->setText(remain);
    wipUi_->wipTotalTimeLabel->setText(total);

    switch (runningstate)
    {
      case CrcSolverState::kSTATE_READY:
          wipUi_->wipPausePushButton->setEnabled(false);
          wipUi_->wipBackgroundPushButton->setEnabled(false);
          wipUi_->wipStopPushButton->setEnabled(false);
          wipUi_->wipClosePushButton->setFocus();
          break;

      case CrcSolverState::kSTATE_PAUSED:
          wipUi_->wipPausePushButton->setEnabled(true);
          wipUi_->wipPausePushButton->setText(tr("Resume"));
          wipUi_->wipStopPushButton->setEnabled(true);
          wipUi_->wipBackgroundPushButton->setEnabled(false);
          wipUi_->wipPausePushButton->setFocus();
          paused_ = true;
          break;

      case CrcSolverState::kSTATE_WORKING:
          wipUi_->wipPausePushButton->setEnabled(true);
          wipUi_->wipPausePushButton->setText(tr("Pause"));
          wipUi_->wipBackgroundPushButton->setEnabled(true);
          wipUi_->wipStopPushButton->setEnabled(true);
          wipUi_->wipClosePushButton->setFocus();
          paused_ = false;
          break;

      default:
          wipUi_->wipPausePushButton->setEnabled(false);
          wipUi_->wipBackgroundPushButton->setEnabled(false);
          wipUi_->wipStopPushButton->setEnabled(false);
          wipUi_->wipClosePushButton->setFocus();
    } // switch
} // WorkInProgressDialog::on_updateGuiInfo


void
WorkInProgressDialog::on_wipBackgroundPushButton_clicked()
{
}


void
WorkInProgressDialog::on_wipClosePushButton_clicked()
{
}


void
WorkInProgressDialog::on_wipPausePushButton_clicked()
{
    if (!paused_)
    {
// ui->wipPausePushButton->setText(tr("Resume"));
        paused_ = true;
    }
    else
    {
        // ui->wipPausePushButton->setText(tr("Pause"));
        paused_ = false;
    }

    emit wipPausePushButtonClicked(paused_);

    LOG_INFO("  emit wipPausePushButtonClicked(%d)", paused_);
}


wipDialogType
WorkInProgressDialog::type() const
{
    return type_;
}


void
WorkInProgressDialog::setType(const wipDialogType& type)
{
    type_ = type;
}


void
WorkInProgressDialog::on_wipStopPushButton_clicked()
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

    emit wipStopPushButtonClicked();
}


bool
WorkInProgressDialog::paused() const
{
    return paused_;
}


void
WorkInProgressDialog::setPaused(bool paused)
{
    paused_ = paused;
}
