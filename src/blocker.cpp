#include "blocker.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTime>
#include <QUrl>

Blocker::Blocker(const QString &listPath, const QString &logPath)
    : m_tools(new DevTools(this))
    , m_listPath(listPath)
    , m_logPath(logPath)
    , m_loaded(false)
    , m_block(false)
{
    connect(m_tools, SIGNAL(attached()), this, SLOT(attached()));
    connect(m_tools, SIGNAL(event(QString, QVariantMap)),
            this, SLOT(protocolEvent(QString, QVariantMap)));
}

void Blocker::attach(int port, const QString &targetId, bool block)
{
    m_block = block;
    if (targetId == m_tools->targetId() && (m_tools->isAttached() || m_tools->isConnecting()))
        return;
    m_tools->setPort(port);
    m_tools->attach(targetId);
}

void Blocker::load()
{
    if (m_loaded)
        return;
    m_loaded = true;
    QElapsedTimer timer;
    timer.start();
    QFile file(m_listPath);
    if (file.open(QIODevice::ReadOnly))
        m_blocklist = file.readAll().split('\n').toSet();
    log(QString("content blocklist: %1 domains in %2 ms").arg(m_blocklist.size()).arg(timer.elapsed()));
}

void Blocker::attached()
{
    // Auth challenges reach DevTools only for requests that Fetch intercepts,
    // so it is always on: for every request with a blocklist, else (blocking
    // off, or no list) for the pages themselves, one round trip per page.
    QVariantMap params;
    params["handleAuthRequests"] = true;
    // Already loaded, unless the setting was turned on after the app started.
    if (m_block)
        load();
    if (!m_block || m_blocklist.isEmpty()) {
        QVariantMap pattern;
        pattern["resourceType"] = QString("Document");
        params["patterns"] = QVariantList() << pattern;
    }
    m_tools->call("Fetch.enable", params);
}

void Blocker::answerAuth(const QString &requestId, bool provide, const QString &user, const QString &password)
{
    QVariantMap response;
    response["response"] = QString(provide ? "ProvideCredentials" : "CancelAuth");
    if (provide) {
        response["username"] = user;
        response["password"] = password;
    }
    QVariantMap params;
    params["requestId"] = requestId;
    params["authChallengeResponse"] = response;
    m_tools->call("Fetch.continueWithAuth", params);
}

void Blocker::protocolEvent(const QString &method, const QVariantMap &params)
{
    if (method == "Fetch.authRequired") {
        const QVariantMap challenge = params.value("authChallenge").toMap();
        const QString origin = challenge.value("origin").toString();
        log("login asked by " + origin);
        emit authRequired(params.value("requestId").toString(), origin, challenge.value("realm").toString());
        return;
    }
    if (method != "Fetch.requestPaused")
        return;
    // A domain on the content blocklist, or under one; not pages themselves.
    QVariantMap reply;
    reply["requestId"] = params.value("requestId");
    const QString host = QUrl(params.value("request").toMap().value("url").toString()).host();
    QByteArray name = host.toLatin1();
    bool blocked = false;
    if (params.value("resourceType").toString() != "Document") {
        while (!blocked && name.contains('.')) {
            blocked = m_blocklist.contains(name);
            name = name.mid(name.indexOf('.') + 1);
        }
    }
    if (blocked) {
        log("blocked " + host);
        reply["errorReason"] = QString("BlockedByClient");
        m_tools->call("Fetch.failRequest", reply);
    } else {
        m_tools->call("Fetch.continueRequest", reply);
    }
}

// The same line format as Browser::log; Browser trims the file.
void Blocker::log(const QString &line)
{
    QFile file(m_logPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append))
        file.write(QString("[chromeberry %1] %2\n")
                       .arg(QTime::currentTime().toString("hh:mm:ss"), line).toUtf8());
}
