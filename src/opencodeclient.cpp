// SPDX-License-Identifier: GPL-2.0-or-later

#include "opencodeclient.h"

#include <KLocalizedString>

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QTimer>
#include <QUrlQuery>

#include <utility>

namespace
{
constexpr int kRequestTimeoutMs = 15000;
constexpr int kPollIntervalMs = 600;
// An agent run can take minutes; 250 attempts at 600ms is a ~2.5 minute ceiling
// before we give up and say so, rather than spinning forever.
constexpr int kPollAttempts = 250;
constexpr const char *kServicePath = "/opencode/service.json";

class Credentials
{
public:
    QUrl url;
    QString password;
    bool hasUrl = false;
    bool hasPassword = false;
};

Credentials readCredentials()
{
    Credentials out;

    const auto readJson = [](const QString &base) {
        QFile file(base + QLatin1String(kServicePath));
        if (!file.open(QIODevice::ReadOnly)) {
            return QJsonObject();
        }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        return doc.isObject() ? doc.object() : QJsonObject();
    };

    const QJsonObject state =
        readJson(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation));
    const QJsonObject config =
        readJson(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));

    const QJsonValue url = state.value(QStringLiteral("url"));
    if (url.isString() && !url.toString().isEmpty()) {
        out.url = QUrl(url.toString());
        out.hasUrl = !out.url.isEmpty();
    }

    // The state copy is the client registration and carries both fields; the
    // config copy is older and keeps only the password, so it is the fallback.
    const QJsonValue fromState = state.value(QStringLiteral("password"));
    const QJsonValue password = fromState.isString() ? fromState : config.value(QStringLiteral("password"));
    if (password.isString() && !password.toString().isEmpty()) {
        out.password = password.toString();
        out.hasPassword = true;
    }

    return out;
}
}

OpenCodeClient::OpenCodeClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_pollTimer(new QTimer(this))
{
    loadCredentials();

    m_pollTimer->setInterval(kPollIntervalMs);
    connect(m_pollTimer, &QTimer::timeout, this, &OpenCodeClient::pollOnce);
}

void OpenCodeClient::loadCredentials()
{
    const Credentials credentials = readCredentials();
    m_base = credentials.hasUrl ? credentials.url : QUrl();
    m_password = credentials.hasPassword ? credentials.password : QString();
}

bool OpenCodeClient::hasCredentials() const
{
    return !m_base.isEmpty() && !m_password.isEmpty();
}

QUrl OpenCodeClient::endpoint(const QString &pathAndQuery) const
{
    return QUrl(m_base.toString() + pathAndQuery);
}

void OpenCodeClient::probe()
{
    loadCredentials(); // the service may have restarted on a new port since we last looked
    if (!hasCredentials()) {
        Q_EMIT statusChanged(false, i18n("No OpenCode service registration found"));
        return;
    }

    get(QStringLiteral("/api/info"), [this](int status, const QJsonObject &body, const QString &error) {
        if (status == 200) {
            const QString version = body.value(QStringLiteral("version")).toString();
            Q_EMIT statusChanged(true,
                                 i18n("Connected to OpenCode %1 at %2", version, m_base.toString()));
        } else {
            Q_EMIT statusChanged(false, error);
        }
    });
}

void OpenCodeClient::get(const QString &pathAndQuery, const HttpCallback &done)
{
    dispatch(pathAndQuery, QByteArray(), false, done);
}

void OpenCodeClient::post(const QString &pathAndQuery, const QJsonObject &payload, const HttpCallback &done)
{
    dispatch(pathAndQuery, QJsonDocument(payload).toJson(QJsonDocument::Compact), true, done);
}

void OpenCodeClient::dispatch(const QString &pathAndQuery,
                              const QByteArray &payload,
                              bool isPost,
                              const HttpCallback &done)
{
    if (!hasCredentials()) {
        done(0, QJsonObject(), i18n("No OpenCode service registration found"));
        return;
    }

    QNetworkRequest request(endpoint(pathAndQuery));
    request.setTransferTimeout(kRequestTimeoutMs);
    request.setRawHeader("Accept", QByteArrayLiteral("application/json"));
    // The service only accepts Basic with the literal user name "opencode",
    // which is what the CLI sends; anything else gets a 401.
    request.setRawHeader("Authorization",
                         QByteArrayLiteral("Basic ") + (QByteArrayLiteral("opencode:") + m_password.toUtf8()).toBase64());
    if (isPost) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    }

    QNetworkReply *reply = isPost ? m_nam->post(request, payload) : m_nam->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->readAll();
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        const QJsonObject body = doc.isObject() ? doc.object() : QJsonObject();

        QString error;
        if (status < 200 || status >= 300) {
            // Prefer the body: OpenCode puts a useful message in the error JSON.
            error = raw.isEmpty() ? reply->errorString() : QString::fromUtf8(raw.left(400));
        } else if (reply->error() != QNetworkReply::NoError && status == 0) {
            error = reply->errorString();
        }

        reply->deleteLater();
        done(status, body, error);
    });
}

void OpenCodeClient::requestSessions(const QString &directory)
{
    if (!hasCredentials()) {
        Q_EMIT requestFailed(i18n("Sessions"), i18n("No OpenCode service registration found"));
        return;
    }

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("directory"), directory);

    get(QStringLiteral("/api/session?") + query.query(QUrl::FullyEncoded),
        [this, directory](int status, const QJsonObject &body, const QString &error) {
            if (status != 200) {
                Q_EMIT requestFailed(i18n("Sessions"), error);
                return;
            }

            QList<OpenCodeSession> sessions;
            const QJsonArray data = body.value(QStringLiteral("data")).toArray();
            for (const QJsonValue &value : data) {
                const QJsonObject info = value.toObject();
                OpenCodeSession session;
                session.id = info.value(QStringLiteral("id")).toString();
                session.title = info.value(QStringLiteral("title")).toString();
                session.directory =
                    info.value(QStringLiteral("location")).toObject().value(QStringLiteral("directory")).toString();
                if (!session.id.isEmpty()) {
                    sessions.append(session);
                }
            }
            Q_EMIT sessionsFound(directory, sessions);
        });
}

void OpenCodeClient::createSession(const QString &directory, const QString &title)
{
    if (!hasCredentials()) {
        Q_EMIT requestFailed(i18n("New session"), i18n("No OpenCode service registration found"));
        return;
    }

    const QJsonObject location{{QStringLiteral("directory"), directory}};
    const QJsonObject payload{{QStringLiteral("title"), title}, {QStringLiteral("location"), location}};

    post(QStringLiteral("/api/session"), payload, [this, directory](int status, const QJsonObject &body, const QString &error) {
        if (status != 200) {
            Q_EMIT requestFailed(i18n("New session"), error);
            return;
        }
        const QString id = body.value(QStringLiteral("data")).toObject().value(QStringLiteral("id")).toString();
        if (id.isEmpty()) {
            Q_EMIT requestFailed(i18n("New session"), i18n("OpenCode returned no session id"));
            return;
        }
        Q_EMIT sessionCreated(id, directory);
    });
}

void OpenCodeClient::sendPrompt(const QString &sessionId, const QString &text)
{
    if (!hasCredentials()) {
        Q_EMIT requestFailed(i18n("Prompt"), i18n("No OpenCode service registration found"));
        return;
    }

    const QJsonObject payload{{QStringLiteral("text"), text}};
    post(QStringLiteral("/api/session/") + sessionId + QStringLiteral("/prompt"),
         payload,
         [this, sessionId](int status, const QJsonObject &body, const QString &error) {
             if (status != 200) {
                 Q_EMIT requestFailed(i18n("Prompt"), error);
                 return;
             }

             // The prompt endpoint answers with the queued inbox item, not the
             // reply, so remember when it was accepted and poll for the first
             // assistant message written after that point.
             const qint64 accepted =
                 static_cast<qint64>(body.value(QStringLiteral("data"))
                                         .toObject()
                                         .value(QStringLiteral("time"))
                                         .toObject()
                                         .value(QStringLiteral("created"))
                                         .toDouble());
             m_pollSession = sessionId;
             m_pollSince = accepted > 0 ? accepted : QDateTime::currentMSecsSinceEpoch();
             m_pollAttemptsLeft = kPollAttempts;
             m_pollInFlight = false;
             m_pollTimer->start();
         });
}

void OpenCodeClient::pollOnce()
{
    if (!hasCredentials()) {
        m_pollTimer->stop();
        Q_EMIT requestFailed(i18n("Reply"), i18n("Lost the OpenCode service registration"));
        return;
    }
    if (m_pollInFlight) {
        return; // the previous tick is still on the wire
    }

    m_pollInFlight = true;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("order"), QStringLiteral("desc"));
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("50"));

    get(QStringLiteral("/api/session/") + m_pollSession + QStringLiteral("/message?")
            + query.query(QUrl::FullyEncoded),
        [this](int status, const QJsonObject &body, const QString &error) {
            m_pollInFlight = false;
            --m_pollAttemptsLeft;

            if (status != 200) {
                m_pollTimer->stop();
                Q_EMIT requestFailed(i18n("Reply"), error);
                return;
            }

            const QJsonArray data = body.value(QStringLiteral("data")).toArray();
            for (const QJsonValue &value : data) {
                const QJsonObject message = value.toObject();
                if (message.value(QStringLiteral("type")).toString() != QLatin1String("assistant")) {
                    continue;
                }
                const qint64 created =
                    static_cast<qint64>(message.value(QStringLiteral("time"))
                                            .toObject()
                                            .value(QStringLiteral("created"))
                                            .toDouble());
                if (created < m_pollSince) {
                    continue;
                }

                QStringList parts;
                const QJsonArray content = message.value(QStringLiteral("content")).toArray();
                for (const QJsonValue &part : content) {
                    const QJsonObject piece = part.toObject();
                    if (piece.value(QStringLiteral("type")).toString() == QLatin1String("text")) {
                        parts.append(piece.value(QStringLiteral("text")).toString());
                    }
                }
                if (parts.isEmpty()) {
                    continue; // a reply with only tool calls so far; keep waiting
                }

                m_pollTimer->stop();
                Q_EMIT replyReceived(m_pollSession, parts.join(QStringLiteral("\n\n")));
                return;
            }

            if (m_pollAttemptsLeft <= 0) {
                m_pollTimer->stop();
                Q_EMIT requestFailed(i18n("Reply"), i18n("Timed out waiting for OpenCode to answer"));
            }
        });
}
