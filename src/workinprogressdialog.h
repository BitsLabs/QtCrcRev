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
public slots:
  void on_updateGuiInfo(const QString &op,
                        const QString &extra,
                        const double  percentage,
                        const QString &elapsed,
                        const QString &remain,
                        const QString &total);

private slots:
  void on_wipBackgroundPushButton_clicked();
  void on_wipClosePushButton_clicked();
  void on_wipPausePushButton_clicked();
  void on_wipHidePushButton_clicked();

private:
  Ui::WorkInProgressDialog *ui;
};


#endif // WORKINPROGRESSDIALOG_H
