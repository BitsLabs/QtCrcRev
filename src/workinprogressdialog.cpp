#include "workinprogressdialog.h"
#include "ui_workinprogressdialog.h"

WorkInProgressDialog::WorkInProgressDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::WorkInProgressDialog)
{
  ui->setupUi(this);
}


WorkInProgressDialog::~WorkInProgressDialog()
{
  delete ui;
}
