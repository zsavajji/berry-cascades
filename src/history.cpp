#include "history.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QtConcurrentRun>
#include <QStringList>

#include <bb/data/JsonDataAccess>

namespace {

const int kMaxEntries = 1000;

void writeJson(const QVariantList &entries, const QString &path)
{
    bb::data::JsonDataAccess json;
    json.save(QVariant(entries), path);
}

QVariantList readJson(const QString &path)
{
    if (!QFile::exists(path))
        return QVariantList();
    bb::data::JsonDataAccess json;
    const QVariant data = json.load(path);
    if (json.hasError())
        return QVariantList();
    return data.toList();
}

bool matchesWords(const QVariantMap &entry, const QStringList &words)
{
    const QString url = entry.value("url").toString();
    const QString title = entry.value("title").toString();
    foreach (const QString &w, words) {
        if (!url.contains(w, Qt::CaseInsensitive) && !title.contains(w, Qt::CaseInsensitive))
            return false;
    }
    return true;
}

}  // namespace

History::History(QObject *parent)
    : QObject(parent)
    , m_read(false)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(2000);
    connect(&m_saveTimer, SIGNAL(timeout()), this, SLOT(save()));

    // Read on a pool thread, so the first frame does not wait for it.
    connect(&m_reading, SIGNAL(finished()), this, SLOT(read()));
    m_reading.setFuture(QtConcurrent::run(readJson, path()));
}

History::~History()
{
    if (m_saveTimer.isActive())
        save();
    m_saving.waitForFinished();
}

QString History::path() const
{
    return QDir::homePath() + "/history.json";
}

void History::load()
{
    // The entries once read; the first call before the read is done waits
    // for it (QFutureWatcher::result() blocks).
    if (m_read)
        return;
    m_entries = m_reading.result();
    m_read = true;
}

void History::read()
{
    load();
    // Always emit: the count bound in QML was 0 until now, even if a call
    // already loaded the entries.
    emit changed();
}

void History::save()
{
    m_saveTimer.stop();
    // One save at a time, in order; the list is copied (it is implicitly
    // shared), so the UI thread can go on changing its own.
    m_saving.waitForFinished();
    m_saving = QtConcurrent::run(writeJson, m_entries, path());
}

void History::visit(const QString &url, const QString &title)
{
    load();
    if (!url.startsWith("http://") && !url.startsWith("https://"))
        return;

    if (!m_entries.isEmpty()) {
        QVariantMap top = m_entries.first().toMap();
        if (top.value("url").toString() == url) {
            if (!title.isEmpty() && top.value("title").toString() != title) {
                top["title"] = title;
                m_entries[0] = top;
                emit changed();
                m_saveTimer.start();
            }
            return;
        }
    }

    int visits = 0;
    for (int i = m_entries.size() - 1; i >= 0; --i) {
        const QVariantMap entry = m_entries.at(i).toMap();
        if (entry.value("url").toString() == url) {
            visits = entry.value("visits").toInt();
            m_entries.removeAt(i);
        }
    }
    QVariantMap entry;
    entry["url"] = url;
    entry["title"] = title;
    entry["visits"] = visits + 1;
    entry["time"] = QDateTime::currentMSecsSinceEpoch();
    m_entries.prepend(entry);
    while (m_entries.size() > kMaxEntries)
        m_entries.removeLast();
    emit changed();
    m_saveTimer.start();
}

QVariantList History::matches(const QString &text, int limit)
{
    load();
    const QStringList words = text.split(' ', QString::SkipEmptyParts);
    QVariantList found;
    if (words.isEmpty())
        return found;
    foreach (const QVariant &e, m_entries) {
        const QVariantMap entry = e.toMap();
        if (matchesWords(entry, words))
            found.append(entry);
    }
    // Most visited first; the list is newest first, so a stable sort keeps
    // recent pages ahead among equals.
    for (int i = 1; i < found.size(); ++i) {
        for (int j = i; j > 0 && found.at(j).toMap().value("visits").toInt()
                                  > found.at(j - 1).toMap().value("visits").toInt(); --j)
            found.swap(j, j - 1);
    }
    return found.mid(0, limit);
}

QVariantList History::rows(const QString &text, int limit)
{
    load();
    const QStringList words = text.split(' ', QString::SkipEmptyParts);
    QVariantList found;
    foreach (const QVariant &e, m_entries) {
        if (found.size() >= limit)
            break;
        const QVariantMap entry = e.toMap();
        if (!matchesWords(entry, words))
            continue;
        const QString url = entry.value("url").toString();
        const QString title = entry.value("title").toString();
        QVariantMap row;
        row["title"] = title.isEmpty() ? url : title;
        row["url"] = url;
        row["when"] = QDateTime::fromMSecsSinceEpoch(entry.value("time").toLongLong())
                          .toString("d MMM hh:mm");
        found.append(row);
    }
    return found;
}

void History::remove(const QString &url)
{
    load();
    for (int i = m_entries.size() - 1; i >= 0; --i) {
        if (m_entries.at(i).toMap().value("url").toString() == url)
            m_entries.removeAt(i);
    }
    emit changed();
    m_saveTimer.start();
}

void History::clear()
{
    load();
    m_entries.clear();
    emit changed();
    save();
}
