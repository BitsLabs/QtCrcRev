// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <QApplication>
#include "mainwindow.h"
#include "version.h"

int
main(int argc, char* argv[])
{
  QApplication application(argc, argv);

  QCoreApplication::setOrganizationName(PRODUCT_COMPANY_NAME);
  QCoreApplication::setApplicationName(PRODUCT_PRODUCT_NAME);
  QCoreApplication::setApplicationVersion(PRODUCT_VERSION_FULL_STR);
  QGuiApplication::setApplicationDisplayName(PRODUCT_PRODUCT_NAME);

  MainWindow mainwindow;
  mainwindow.show();
  return application.exec();
}
