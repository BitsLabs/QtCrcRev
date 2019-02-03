#include <QMessageBox>
#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"
#include "logger.h"
#include "crcsolver.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget *parent)
  : QDialog(parent, Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint)
  , m_paused(false)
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
WorkInProgressDialog::on_updateGuiInfo(const QString     &op,
                                       const QString     &extra,
                                       const double      percentage,
                                       const QString     &elapsed,
                                       const QString     &remain,
                                       const QString     &total,
                                       const SolverState runningstate)
{
  ui->wipOpNameLabel->setText(op);
  ui->wipExtraInfoLabel->setText(extra);
  ui->wipProgressBar->setValue(static_cast<int>(percentage));
  ui->wipPercentageLabel->setText(QString::number(percentage, 'f', 2) + "%");
  ui->wipElapsedTimeLabel->setText(elapsed);
  ui->wipRemainTimeLabel->setText(remain);
  ui->wipTotalTimeLabel->setText(total);

  if (runningstate == SolverState::kSOLVER_STATE_PAUSED)
  {
    ui->wipPausePushButton->setText(tr("Resume"));
    m_paused = true;
  }
  else if (runningstate == SolverState::kSOLVER_STATE_PLAYING)
  {
    ui->wipPausePushButton->setText(tr("Pause"));
    m_paused = false;
  }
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
  if (!m_paused)
  {
// ui->wipPausePushButton->setText(tr("Resume"));
    m_paused = true;
  }
  else
  {
    // ui->wipPausePushButton->setText(tr("Pause"));
    m_paused = false;
  }

  emit wipPausePushButtonClicked(m_paused);
  LOG_INFO("  emit wipPausePushButtonClicked(%d)", m_paused);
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
