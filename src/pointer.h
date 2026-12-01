#ifndef BERRY_POINTER_H
#define BERRY_POINTER_H

#include <QAtomicInt>
#include <QByteArray>
#include <QString>
#include <QThread>
#include <screen/screen.h>

// Screen's own trackpad cursor (the stock browser's, drawn by the compositor
// outside the app's picture). A trackpad (jog) session in pointer mode makes
// Screen turn the trackpad into the cursor. Pointer mode works only on the
// focused window, Cascades', and Cascades reads that window's events, so the
// session is made on its window and the cursor's events are caught by a
// window of ours over the page: never drawn, sensitive to everything
// (ALWAYS | NO_FOCUS | CONTINUE), which lets every event go on to the engine
// window under it, touches included. The engine reads no pointer events
// itself, so the app sends them to the page over DevTools.
class SystemCursor : public QThread
{
    Q_OBJECT

public:
    // page: the engine window's position, size and z in the app window.
    SystemCursor(screen_window_t appWindow, const QByteArray &group, int width, int height, const int page[5],
                 QObject *parent);
    ~SystemCursor();
    void stop() { m_stop = 1; }

signals:
    void log(const QString &line);
    // The tip in the app window's pixels, and the buttons.
    void pointer(int x, int y, int buttons);

protected:
    void run();

private:
    screen_window_t m_appWindow;
    QByteArray m_group;
    int m_width, m_height;
    int m_page[5];
    QAtomicInt m_stop;
};

#endif
