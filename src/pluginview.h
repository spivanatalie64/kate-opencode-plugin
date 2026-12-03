// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "opencodeclient.h"

#include <QWidget>

class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

namespace KTextEditor
{
class MainWindow;
class Plugin;
class View;
}

/**
 * The tool view: session list for the directory of the active document, a
 * prompt box, and the reply log. Everything it says about the service comes
 * from OpenCodeClient, so the view never blocks the event loop.
 */
class OpenCodePluginView : public QWidget
{
    Q_OBJECT

public:
    OpenCodePluginView(KTextEditor::MainWindow *mainWindow, QWidget *parent);

private Q_SLOTS:
    void refreshSessions();
    void handleNewSession();
    void handleSend();
    void handleViewChanged(KTextEditor::View *view);
    void handleStatus(bool reachable, const QString &detail);
    void handleSessions(const QString &directory, const QList<OpenCodeSession> &sessions);
    void handleSessionCreated(const QString &sessionId, const QString &directory);
    void handleReply(const QString &sessionId, const QString &text);
    void handleFailure(const QString &context, const QString &detail);

private:
    QString activeDirectory() const;
    QString selectedSessionId() const;
    void updateDirectoryLabel();
    void addSessionItem(const QString &sessionId, const QString &title, bool select);
    void sendTo(const QString &sessionId, const QString &text);
    void log(const QString &line);
    void setBusy(bool busy);

    KTextEditor::MainWindow *m_mainWindow = nullptr;
    OpenCodeClient *m_client = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_directory = nullptr;
    QListWidget *m_sessions = nullptr;
    QPlainTextEdit *m_prompt = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QPushButton *m_send = nullptr;
    QPushButton *m_newSession = nullptr;
    QString m_connectedText;
    QString m_pendingPrompt;
};
