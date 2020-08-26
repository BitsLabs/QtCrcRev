#include <QMessageBox>
#include <QCloseEvent>
#include "wipdialog.h"
#include "ui_wipdialog.h"
#include "logger.h"
#include "crcsolver.h"

WipDialog::WipDialog(QWidget* parent)
    : QDialog(parent, Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint)
    , wipUi_(new Ui::WipDialog)
    , paused_(false)
{
    wipUi_->setupUi(this);
    connect(wipUi_->wipClosePushButton, &QPushButton::clicked, this, &WipDialog::close);
    setWindowFlag(Qt::WindowStaysOnTopHint);
}


WipDialog::~WipDialog()
{
    delete wipUi_;
}


void
WipDialog::on_updateGuiInfo(const QString&       op,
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
} // WipDialog::on_updateGuiInfo


void
WipDialog::on_wipBackgroundPushButton_clicked()
{
}


void
WipDialog::on_wipClosePushButton_clicked()
{
}


void
WipDialog::on_wipPausePushButton_clicked()
{
    if (!paused_)
    {
        paused_ = true;
    }
    else
    {
        paused_ = false;
    }

    emit wipPausePushButtonClicked(paused_);

    LOG_INFO("  emit wipPausePushButtonClicked(%d)", paused_);
}


wipDialogType
WipDialog::type() const
{
    return type_;
}


void
WipDialog::setType(const wipDialogType& type)
{
    type_ = type;
}


void
WipDialog::on_wipStopPushButton_clicked()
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


Ui::WipDialog*
WipDialog::wipUi() const
{
    return wipUi_;
}


bool
WipDialog::paused() const
{
    return paused_;
}


void
WipDialog::setPaused(bool paused)
{
    paused_ = paused;
}


void
WipDialog::closeEvent(QCloseEvent* e)
{
    LOG_INFO("closeEvent: event type %d", e->type());
    e->accept();
}
