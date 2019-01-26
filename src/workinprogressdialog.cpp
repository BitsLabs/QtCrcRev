#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"
#include "logger.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::WorkInProgressDialog)
{
  ui->setupUi(this);
  setAttribute(Qt::WA_DeleteOnClose,true);
}


WorkInProgressDialog::~WorkInProgressDialog()
{
  delete ui;
  LOG_INFO("%s called",__FUNCTION__);
}
