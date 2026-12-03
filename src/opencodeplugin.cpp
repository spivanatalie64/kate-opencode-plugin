// SPDX-License-Identifier: GPL-2.0-or-later

#include "opencodeplugin.h"
#include "pluginview.h"

#include <KLocalizedString>
#include <KPluginFactory>
#include <KTextEditor/MainWindow>

#include <QIcon>
#include <QVBoxLayout>

KateOpenCodePlugin::KateOpenCodePlugin(QObject *parent, const QVariantList &args)
    : KTextEditor::Plugin(parent)
{
    Q_UNUSED(args)
}

QObject *KateOpenCodePlugin::createView(KTextEditor::MainWindow *mainWindow)
{
    QWidget *container = mainWindow->createToolView(this,
                                                    QStringLiteral("kateopencodeplugin"),
                                                    KTextEditor::MainWindow::Bottom,
                                                    QIcon::fromTheme(QStringLiteral("ai.opencode.desktop")),
                                                    i18n("OpenCode"));
    if (!container) {
        // The identifier is already taken (a second main window racing the
        // first, or a leftover tool view); kate logs that, we just bail out.
        return nullptr;
    }

    auto *view = new OpenCodePluginView(mainWindow, container);
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view);
    return view;
}

// The JSON file is compiled into the .so as Q_PLUGIN_METADATA; kate reads it
// through KPluginMetaData to list the plugin in Settings -> Plugins.
K_PLUGIN_FACTORY_WITH_JSON(KateOpenCodePluginFactory,
                           "kateopencodeplugin.json",
                           registerPlugin<KateOpenCodePlugin>();)

#include "opencodeplugin.moc"
