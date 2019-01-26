#include "crclookuptabledialog.h"
#include "ui_crclookuptabledialog.h"
#include "logger.h"
CrcLookupTableDialog::CrcLookupTableDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::CrcLookupTableDialog)
{
  ui->setupUi(this);
}


CrcLookupTableDialog::~CrcLookupTableDialog()
{
  delete ui;
  LOG_INFO("%s called", __FUNCTION__);
}
