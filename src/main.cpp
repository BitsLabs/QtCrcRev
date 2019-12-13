/*
 *==============================================================================
 * Copyright (c) 2014,2015,2016 gwang at larixsoft.com
 * This file is part of CRC Calculator project
 *
 * CRC Calculator is free software: you can redistribute it and/or modify it
 * under
 * the  terms  of the GNU General Public License as published by the Free
 * Software
 * Foundation,  either  version  3  of the License, or (at your option) any
 * later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
 * A
 * PARTICULAR PURPOSE.  See the GNU General Public License for more details.
 *
 * You  should  have  received  a copy of the GNU General Public License along
 * with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *=============================================================================
 */

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QStandardPaths>
#include "mainwindow.h"
#include "version.h"
#include "logger.h"
#include "model.h"
#include "constants.h"


/*INDENT_DISABLE*/
Q_DECLARE_METATYPE(boost::multiprecision::uint128_t)
Q_DECLARE_METATYPE(std::size_t)
Q_DECLARE_METATYPE(Qt::HANDLE)
Q_DECLARE_METATYPE(model_t)
/*INDENT_ENABLE*/

namespace {
bool
options()
{
  QCommandLineParser cmdparser;

  cmdparser.setApplicationDescription("CRC calculator and reverse calculator");
  cmdparser.addHelpOption();
  cmdparser.addVersionOption();
  return false;
}


void
parseModelXMLfiles()
{

}


void
initAllCrcAlgorithms(std::shared_ptr<QMap<QString, CrcParams>> &algorithms)
{
  //int num = sizeof(constants::kPredefinedCrcAlgorithms) / sizeof(CrcParams);

  for (auto & params: constants::kPredefinedCrcAlgorithms)
  {
    //CrcParams params = constants::kPredefinedCrcAlgorithms[i];
    algorithms->insert(params.name, params);
  }
}


void
registerMetaTypes()
{
  qRegisterMetaType<boost::multiprecision::uint128_t>("uint128_t");
  qRegisterMetaType<std::size_t>("std::size_t");
  qRegisterMetaType<Qt::HANDLE>("Qt::HANDLE");
  qRegisterMetaType<model_t>("model_t");
  qRegisterMetaType<CrcSolverState>("SolverState");
}


void
setupApplications()
{
  QCoreApplication::setOrganizationName(PRODUCT_COMPANY_NAME_SHORT);
  QCoreApplication::setOrganizationDomain(PRODUCT_COMPANY_DOMAIN);
  QCoreApplication::setApplicationName(PRODUCT_PRODUCT_NAME);
  QCoreApplication::setApplicationVersion(PRODUCT_VERSION_FULL_STR);
  QGuiApplication::setApplicationDisplayName(PRODUCT_PRODUCT_NAME);
}
}

int
main(int argc, char *argv[])
{
  QApplication application(argc, argv);

  registerMetaTypes();
  setupApplications();

  std::shared_ptr<QMap<QString, CrcParams>> algorithms = std::make_shared<QMap<QString, CrcParams>>();
  initAllCrcAlgorithms(algorithms);
  MainWindow mainwindow;
  mainwindow.updatePredefinedAlgorithms(algorithms);
  mainwindow.show();
  return application.exec();
}
