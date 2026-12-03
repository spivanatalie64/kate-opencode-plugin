// SPDX-License-Identifier: GPL-2.0-or-later

#include "pluginview.h"

#include <KLocalizedString>
#include <KTextEditor/Document>
#include <KTextEditor/MainWindow>
#include <KTextEditor/View>

#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

OpenCodePluginView::OpenCodePluginView(KTextEditor::MainWindow *mainWindow, QWidget *parent)
    : QWidget(parent)
    , m_mainWindow(mainWindow)
    , m_client(new OpenCodeClient(this))
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(4, 4, 4, 4);

    auto *topRow = new QHBoxLayout();
    m_status = new QLabel(this);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_status->setWordWrap(true);
    auto *refresh = new QPushButton(i18n("&Refresh"), this);
    topRow->addWidget(m_status, 1);
    topRow->addWidget(refresh);
    root->addLayout(topRow);

    m_directory = new QLabel(this);
    m_directory->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_directory->setWordWrap(true);
    root->addWidget(m_directory);

    m_sessions = new QListWidget(this);
    m_sessions->setAlternatingRowColors(true);
    m_sessions->setToolTip(i18n("OpenCode sessions for this directory"));
    root->addWidget(m_sessions, 1);

    m_prompt = new QPlainTextEdit(this);
    m_prompt->setPlaceholderText(i18n("Ask OpenCode about the file you are editing…"));
    m_prompt->setMaximumHeight(96);
    root->addWidget(m_prompt);

    auto *buttonRow = new QHBoxLayout();
    m_newSession = new QPushButton(i18n("&New session"), this);
    m_send = new QPushButton(i18n("&Send"), this);
    m_send->setDefault(true);
    buttonRow->addWidget(m_newSession);
    buttonRow->addWidget(m_send);
    buttonRow->addStretch(1);
    root->addLayout(buttonRow);

    m_output = new QPlainTextEdit(this);
    m_output->setReadOnly(true);
    m_output->setMaximumBlockCount(5000);
    root->addWidget(m_output, 2);

    auto *sendShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Return")), this);

    connect(refresh, &QPushButton::clicked, this, &OpenCodePluginView::refreshSessions);
    connect(m_newSession, &QPushButton::clicked, this, &OpenCodePluginView::handleNewSession);
    connect(m_send, &QPushButton::clicked, this, &OpenCodePluginView::handleSend);
    connect(sendShortcut, &QShortcut::activated, this, &OpenCodePluginView::handleSend);
    connect(m_client, &OpenCodeClient::statusChanged, this, &OpenCodePluginView::handleStatus);
    connect(m_client, &OpenCodeClient::sessionsFound, this, &OpenCodePluginView::handleSessions);
    connect(m_client, &OpenCodeClient::sessionCreated, this, &OpenCodePluginView::handleSessionCreated);
    connect(m_client, &OpenCodeClient::replyReceived, this, &OpenCodePluginView::handleReply);
    connect(m_client, &OpenCodeClient::requestFailed, this, &OpenCodePluginView::handleFailure);
    // Kate does not tell us when a tab changes the file in place, but a view
    // change always can, so the session list follows the view.
    connect(m_mainWindow, &KTextEditor::MainWindow::viewChanged, this, &OpenCodePluginView::handleViewChanged);

    updateDirectoryLabel();
    m_client->probe();
}

QString OpenCodePluginView::activeDirectory() const
{
    KTextEditor::View *view = m_mainWindow ? m_mainWindow->activeView() : nullptr;
    if (!view || !view->document()) {
        return QDir::homePath();
    }
    const QString file = view->document()->url().toLocalFile();
    if (file.isEmpty()) {
        // Untitled buffer: OpenCode still needs a directory, and home is where
        // an unsaved scratch file would land if it were ever written out.
        return QDir::homePath();
    }
    return QFileInfo(file).absolutePath();
}

QString OpenCodePluginView::selectedSessionId() const
{
    const QList<QListWidgetItem *> selected = m_sessions->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    return selected.first()->data(Qt::UserRole).toString();
}

void OpenCodePluginView::updateDirectoryLabel()
{
    m_directory->setText(i18n("Directory: %1", activeDirectory()));
}

void OpenCodePluginView::addSessionItem(const QString &sessionId, const QString &title, bool select)
{
    auto *item = new QListWidgetItem(title.isEmpty() ? sessionId : title, m_sessions);
    item->setData(Qt::UserRole, sessionId);
    if (select) {
        m_sessions->setCurrentItem(item);
    }
}

void OpenCodePluginView::log(const QString &line)
{
    m_output->appendPlainText(line);
}

void OpenCodePluginView::setBusy(bool busy)
{
    m_send->setEnabled(!busy);
    m_newSession->setEnabled(!busy);
    m_prompt->setReadOnly(busy);
}

void OpenCodePluginView::refreshSessions()
{
    updateDirectoryLabel();
    m_client->requestSessions(activeDirectory());
}

void OpenCodePluginView::handleStatus(bool reachable, const QString &detail)
{
    m_status->setText(detail);
    if (reachable) {
        m_connectedText = detail;
        refreshSessions();
    }
}

void OpenCodePluginView::handleSessions(const QString &directory, const QList<OpenCodeSession> &sessions)
{
    if (directory != activeDirectory()) {
        return; // the file changed under us; a newer request will land
    }

    const QString previous = selectedSessionId();
    m_sessions->clear();
    for (const OpenCodeSession &session : sessions) {
        addSessionItem(session.id, session.title, false);
    }

    if (!previous.isEmpty()) {
        for (int i = 0; i < m_sessions->count(); ++i) {
            if (m_sessions->item(i)->data(Qt::UserRole).toString() == previous) {
                m_sessions->setCurrentRow(i);
                break;
            }
        }
    }

    if (sessions.isEmpty()) {
        m_status->setText(i18n("No OpenCode sessions for this directory yet — write a prompt to start one."));
    }
}

void OpenCodePluginView::handleNewSession()
{
    setBusy(true);
    m_pendingPrompt.clear();
    m_status->setText(i18n("Creating a session…"));
    m_client->createSession(activeDirectory(), i18n("Kate session"));
}

void OpenCodePluginView::handleSend()
{
    const QString text = m_prompt->toPlainText().trimmed();
    if (text.isEmpty()) {
        return;
    }

    const QString sessionId = selectedSessionId();
    if (sessionId.isEmpty()) {
        // Nothing selected: the first prompt creates the session it lives in.
        m_pendingPrompt = text;
        setBusy(true);
        m_status->setText(i18n("Creating a session…"));
        m_client->createSession(activeDirectory(), text.left(60));
        return;
    }

    sendTo(sessionId, text);
}

void OpenCodePluginView::sendTo(const QString &sessionId, const QString &text)
{
    log(i18n("You: %1", text));
    m_prompt->clear();
    setBusy(true);
    m_status->setText(i18n("Waiting for OpenCode…"));
    m_client->sendPrompt(sessionId, text);
}

void OpenCodePluginView::handleSessionCreated(const QString &sessionId, const QString &directory)
{
    if (directory != activeDirectory()) {
        return;
    }
    addSessionItem(sessionId, m_pendingPrompt.left(60), true);

    if (!m_pendingPrompt.isEmpty()) {
        const QString text = m_pendingPrompt;
        m_pendingPrompt.clear();
        sendTo(sessionId, text);
    } else {
        setBusy(false);
        m_status->setText(m_connectedText);
    }
}

void OpenCodePluginView::handleViewChanged(KTextEditor::View *view)
{
    Q_UNUSED(view)
    refreshSessions();
}

void OpenCodePluginView::handleReply(const QString &sessionId, const QString &text)
{
    Q_UNUSED(sessionId)
    setBusy(false);
    log(i18n("OpenCode: %1", text));
    m_status->setText(m_connectedText.isEmpty() ? i18n("Ready") : m_connectedText);
}

void OpenCodePluginView::handleFailure(const QString &context, const QString &detail)
{
    setBusy(false);
    m_pendingPrompt.clear();
    m_status->setText(i18n("%1 failed: %2", context, detail));
}
