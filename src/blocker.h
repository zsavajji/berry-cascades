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
// never wait for the UI thread and the UI thread never parses them.
class Blocker : public QObject
{
    Q_OBJECT

public:
    // No parent: Browser moves it to its worker thread.
    Blocker(const QString &listPath, const QString &logPath);

public slots:
    // Attach to the page target (port, target id); a no-op if already
    // attached or connecting to that target.
    void attach(int port, const QString &targetId);

    // Reads the blocklist once. Browser calls it at app start, so the list is
    // built before the engine's first page and is ready when the blocker attaches.
    void load();

private slots:
    void attached();
    void protocolEvent(const QString &method, const QVariantMap &params);

private:
    void log(const QString &line);

    DevTools *m_tools;  // new DevTools(this) in the constructor, so it moves with the Blocker
    QString m_listPath, m_logPath;
    QSet<QByteArray> m_blocklist;
    bool m_loaded;
};

#endif
