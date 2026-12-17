// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once


#include <QDialog>
#include <QEvent>
#include <QCloseEvent>
#include "crcsolver.h"

namespace Ui {
class WipDialog;
}


class WipDialog : public QDialog
{
  Q_OBJECT

public:
  explicit WipDialog(QWidget *parent = nullptr);
  ~WipDialog();
  void          setPaused(bool paused);

public slots:
  void on_updateGuiInfo(const QString &      op,
                        const QString &      extra,
                        const double         percentage,
                        const QString &      elapsed,
                        const QString &      remain,
                        const QString &      total,
                        const CrcSolverState runningstate);

private slots:
  void on_wipPausePushButton_clicked();
  void on_wipStopPushButton_clicked();

signals:
  void wipStopPushButtonClicked();
  void wipPausePushButtonClicked(bool pause);

private:
  Ui::WipDialog *wipUi_;

  bool           paused_{};
}; // class WipDialog
