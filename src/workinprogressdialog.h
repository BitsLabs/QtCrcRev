#ifndef WORKINPROGRESSDIALOG_H
#define WORKINPROGRESSDIALOG_H

#include <QDialog>

namespace Ui {
  class WorkInProgressDialog;
}

class WorkInProgressDialog : public QDialog
{
  Q_OBJECT

public:
  explicit WorkInProgressDialog(QWidget *parent = 0);
  ~WorkInProgressDialog();

private:
  Ui::WorkInProgressDialog *ui;
};

#endif // WORKINPROGRESSDIALOG_H
