#ifndef WORKINPROGRESSDIALOG_H
#define WORKINPROGRESSDIALOG_H

#include <QDialog>

namespace Ui {
class WorkInProgressDialog;
}
enum class wipDialogType
{
  kWIP_DIALOG_CRC_CALCULATER,
  kWIP_DIALOG_CRC_POLY_SEARCH
};


class WorkInProgressDialog : public QDialog
{
  Q_OBJECT
public:
  explicit WorkInProgressDialog(QWidget *parent = 0);
  ~WorkInProgressDialog();
  wipDialogType type() const;
  void          setType(const wipDialogType &type);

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
  void on_wipStopPushButton_clicked();

private:
  Ui::WorkInProgressDialog *ui;
  wipDialogType m_type;
};


#endif // WORKINPROGRESSDIALOG_H
