#ifndef BERRY_BLOCKER_H
#define BERRY_BLOCKER_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QVariant>

#include "devtools.h"

// The content blocklist, off the UI thread. Its own DevTools connection
// pauses every request of the page (Fetch.enable) until it lets the request
// go or fails it. It lives in Browser's worker thread, so the page's requests
// never wait for the UI thread and the UI thread never parses them. It also
// carries the page's HTTP login challenges, which reach DevTools only for
// requests that Fetch intercepts.
class Blocker : public QObject
{
    Q_OBJECT

public:
    // No parent: Browser moves it to its worker thread.
    Blocker(const QString &listPath, const QString &logPath);

public slots:
    // Attach to the page target (port, target id); a no-op if already
    // attached or connecting to that target. block: filter requests with the
    // blocklist; else only the pages themselves pause, for their logins.
    void attach(int port, const QString &targetId, bool block);

    // The user's answer to authRequired: credentials, or none to cancel.
    void answerAuth(const QString &requestId, bool provide, const QString &user, const QString &password);

    // Reads the blocklist once. Browser calls it at app start, so the list is
    // built before the engine's first page and is ready when the blocker attaches.
    void load();

signals:
    // The page's server asks for a user name and password.
    void authRequired(const QString &requestId, const QString &origin, const QString &realm);

private slots:
    void attached();
    void protocolEvent(const QString &method, const QVariantMap &params);

private:
    void log(const QString &line);

    DevTools *m_tools;  // new DevTools(this) in the constructor, so it moves with the Blocker
    QString m_listPath, m_logPath;
    QSet<QByteArray> m_blocklist;
    bool m_loaded;
    bool m_block;
};

#endif
