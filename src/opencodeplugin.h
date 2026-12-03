// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <KTextEditor/Plugin>

#include <QVariantList>

/**
 * The plugin itself. Kate constructs one of these per application and asks it
 * for a view per main window; all the work happens in OpenCodePluginView.
 */
class KateOpenCodePlugin : public KTextEditor::Plugin
{
    Q_OBJECT

public:
    KateOpenCodePlugin(QObject *parent, const QVariantList &args);

    QObject *createView(KTextEditor::MainWindow *mainWindow) override;
};
