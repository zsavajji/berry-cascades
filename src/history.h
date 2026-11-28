#ifndef BERRY_HISTORY_H
#define BERRY_HISTORY_H

#include <QFuture>
#include <QFutureWatcher>
#include <QObject>
#include <QTimer>
#include <QVariant>

// Pages visited, newest first: {url, title, visits, time (ms since epoch)}.
// Kept in history.json in the app's data folder, at most kMaxEntries, one
// row per address. Feeds the History sheet and the address bar's
// suggestions.
class History : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)

public:
    explicit History(QObject *parent = 0);
    ~History();

    // Not blocking: QML binds it at start, so it is 0 until the file is read.
    int count() const { return m_entries.size(); }

    // A page finished loading. The same address again only updates its title.
    void visit(const QString &url, const QString &title);

    // Entries whose address or title contains every word of text, most
    // visited first.
    QVariantList matches(const QString &text, int limit);

    // The History sheet's rows: entries matching every word of text (all of
    // them when it has none), newest first, at most limit, as {title (the
    // address when there is none), url, when}.
    Q_INVOKABLE QVariantList rows(const QString &text, int limit);

    Q_INVOKABLE void remove(const QString &url);
    Q_INVOKABLE void clear();

signals:
    void changed();

private slots:
    void save();
    void read();

private:
    void load();
    QString path() const;

    QVariantList m_entries;
    QTimer m_saveTimer;
    QFuture<void> m_saving;
    QFutureWatcher<QVariantList> m_reading;
    bool m_read;
};

#endif
