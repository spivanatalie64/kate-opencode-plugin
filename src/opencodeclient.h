// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QTimer;

/** One session as the OpenCode API reports it. */
class OpenCodeSession
{
public:
    QString id;
    QString title;
    QString directory;
};

/**
 * Talks to the shared OpenCode background service.
 *
 * Kate cannot ask the opencode CLI for its port and password, so this reads the
 * same service registration the CLI writes: url + password in
 * $XDG_STATE_HOME/opencode/service.json, with the password-only copy under
 * $XDG_CONFIG_HOME/opencode/service.json as the fallback. The service accepts
 * exactly one scheme — Basic with the literal user name "opencode" — which is
 * what the CLI itself sends.
 */
class OpenCodeClient : public QObject
{
    Q_OBJECT

public:
    using HttpCallback = std::function<void(int status, const QJsonObject &body, const QString &error)>;

    explicit OpenCodeClient(QObject *parent = nullptr);

    /** False when there is no readable service registration at all. */
    bool hasCredentials() const;

public Q_SLOTS:
    void probe();
    void requestSessions(const QString &directory);
    void createSession(const QString &directory, const QString &title);
    void sendPrompt(const QString &sessionId, const QString &text);

Q_SIGNALS:
    void statusChanged(bool reachable, const QString &detail);
    void sessionsFound(const QString &directory, const QList<OpenCodeSession> &sessions);
    void sessionCreated(const QString &sessionId, const QString &directory);
    void replyReceived(const QString &sessionId, const QString &text);
    void requestFailed(const QString &context, const QString &detail);

private:
    void loadCredentials();
    QUrl endpoint(const QString &pathAndQuery) const;
    void get(const QString &pathAndQuery, const HttpCallback &done);
    void post(const QString &pathAndQuery, const QJsonObject &payload, const HttpCallback &done);
    void dispatch(const QString &pathAndQuery, const QByteArray &payload, bool isPost, const HttpCallback &done);
    void pollOnce();

    QNetworkAccessManager *m_nam;
    QUrl m_base;
    QString m_password;
    QTimer *m_pollTimer;

    QString m_pollSession;
    qint64 m_pollSince = 0;
    int m_pollAttemptsLeft = 0;
    bool m_pollInFlight = false;
};
