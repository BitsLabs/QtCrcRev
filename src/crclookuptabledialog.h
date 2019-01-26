#ifndef CRCLOOKUPTABLEDIALOG_H
#define CRCLOOKUPTABLEDIALOG_H

#include <QDialog>

namespace Ui {
  class CrcLookupTableDialog;
}

class CrcLookupTableDialog : public QDialog
{
  Q_OBJECT

public:
  explicit CrcLookupTableDialog(QWidget *parent = 0);
  ~CrcLookupTableDialog();

private:
  Ui::CrcLookupTableDialog *ui;
};

#endif // CRCLOOKUPTABLEDIALOG_H
