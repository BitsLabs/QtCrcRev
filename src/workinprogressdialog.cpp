#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"
#include "logger.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::WorkInProgressDialog)
{
  ui->setupUi(this);
}


WorkInProgressDialog::~WorkInProgressDialog()
{
  delete ui;
  LOG_INFO("%s called", __FUNCTION__);
}


void
WorkInProgressDialog::on_updateGuiInfo(const QString &op,
                                       const QString &extra,
                                       const double  percentage,
                                       const QString &elapsed,
                                       const QString &remain,
                                       const QString &total)
{
  ui->wipOpNameLabel->setText(op);
  ui->wipExtraInfoLabel->setText(extra);
  ui->wipProgressBar->setValue(static_cast<int>(percentage));
  ui->wipPercentageLabel->setText(QString::number(percentage, 'f', 2));
  ui->wipElapsedTimeLabel->setText(elapsed);
  ui->wipRemainTimeLabel->setText(remain);
  ui->wipTotalTimeLabel->setText(total);
}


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
}


void
WorkInProgressDialog::on_wipHidePushButton_clicked()
{
}
