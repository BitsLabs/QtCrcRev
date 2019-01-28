#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"
#include "logger.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget *parent)
  : QDialog(parent, Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint)
  , ui(new Ui::WorkInProgressDialog)
{
  ui->setupUi(this);
  connect(ui->wipClosePushButton, &QPushButton::clicked, this, &WorkInProgressDialog::close);
}


WorkInProgressDialog::~WorkInProgressDialog()
{
  delete ui;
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
  ui->wipPercentageLabel->setText(QString::number(percentage, 'f', 2) + "%");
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


wipDialogType
WorkInProgressDialog::type() const
{
  return m_type;
}


void
WorkInProgressDialog::setType(const wipDialogType &type)
{
  m_type = type;
}


void
WorkInProgressDialog::on_wipStopPushButton_clicked()
{
}
