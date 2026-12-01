#ifndef BERRY_BROWSER_H
#define BERRY_BROWSER_H

#include <QDir>
#include <QElapsedTimer>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QVariant>

#include <bb/AbstractBpsEventHandler>
#include <screen/screen.h>

#include "devtools.h"

namespace bb {
class ImageData;
class UIToolkitSupport;
}

namespace bb {
namespace system {
class InvokeRequest;
}
}

namespace bb {
namespace cascades {
namespace pickers {
class FilePicker;
}
}
}

class Blocker;
class Downloads;
class History;
class SystemCursor;

// The bar's `native` folder. The working directory is the app's sandbox both
// as a plain executable and when /bin/cascades forks the app, where
// applicationDirPath() is /bin.
inline QString appDir() { return QDir::currentPath() + "/app/native"; }

// The browser as QML sees it: starts the Chromium engine as a child process
// whose window lands in the page's ForeignWindowControl, and drives it over
// the DevTools protocol (navigation, history, keys, the page script in
// assets/page.js). Also keeps the bookmarks, the settings and the last
// page, which the next start opens.
class Browser : public QObject, public bb::AbstractBpsEventHandler
{
    Q_OBJECT
    Q_PROPERTY(QString url READ url NOTIFY pageChanged)
    Q_PROPERTY(QString title READ title NOTIFY pageChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY historyChanged)
    Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY historyChanged)
    Q_PROPERTY(QString engineState READ engineState NOTIFY engineStateChanged)
    Q_PROPERTY(QString windowId READ windowId CONSTANT)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY bookmarksChanged)
    Q_PROPERTY(bool bookmarked READ bookmarked NOTIFY bookmarkedChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(bool restartNeeded READ restartNeeded NOTIFY restartNeededChanged)
    Q_PROPERTY(bool selecting READ selecting NOTIFY selectionChanged)
    Q_PROPERTY(QString selectionText READ selectionText NOTIFY selectionChanged)
    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)
    // What the focused page field wants of the keyboard: kind (text, email,
    // url, number, tel, search) and the Enter key's label (go, search, send,
    // next, done, or empty).
    Q_PROPERTY(QString fieldKind READ fieldKind NOTIFY editingChanged)
    Q_PROPERTY(QString fieldEnter READ fieldEnter NOTIFY editingChanged)
    Q_PROPERTY(QString searchName READ searchName NOTIFY searchChanged)
    // A file:// address of the page's icon, or empty.
    Q_PROPERTY(QString icon READ icon NOTIFY iconChanged)
    Q_PROPERTY(QVariant snapshotImage READ snapshotImage NOTIFY snapshotReady)
    // How far the full bar and the title strip are in, 0 (out) to 1 (in).
    Q_PROPERTY(double barsIn READ barsIn NOTIFY barsMoved)
    Q_PROPERTY(double titleIn READ titleIn NOTIFY barsMoved)
    // The on-screen keyboard's height in pixels while it shows, else 0.
    Q_PROPERTY(int keyboardHeight READ keyboardHeight NOTIFY keyboardHeightChanged)
    // The phone's scrolling input, for the settings that go with it: a
    // trackpad (Classic) by HardwareInfo; a touch keyboard (Passport) once
    // it has reported a touch, since no API tells before.
    Q_PROPERTY(bool hasTrackpad READ hasTrackpad CONSTANT)
    Q_PROPERTY(bool hasTouchKeyboard READ hasTouchKeyboard NOTIFY hasTouchKeyboardChanged)

public:
    Browser(History *history, Downloads *downloads, QObject *parent = 0);
    ~Browser();

    QString url() const { return m_url; }
    QString title() const { return m_title; }
    bool loading() const { return m_loading; }
    bool canGoBack() const { return m_historyIndex > 0; }
    bool canGoForward() const { return m_historyIndex >= 0 && m_historyIndex < m_historyIds.size() - 1; }
    QString engineState() const { return m_engineState; }
    QString windowId() const;
    QVariantList bookmarks() const;
    bool bookmarked() const;
    double progress() const { return m_progress; }
    bool restartNeeded() const { return m_restartNeeded; }
    bool selecting() const { return m_selecting; }
    QString selectionText() const { return m_selectionText; }
    bool editing() const { return m_editing; }
    QString fieldKind() const { return m_fieldKind; }
    QString fieldEnter() const { return m_fieldEnter; }
    QString searchName() const;
    QString icon() const { return m_icon; }
    QVariant snapshotImage() const { return m_snapshotImage; }
    double barsIn() const { return m_barsIn; }
    double titleIn() const { return m_titleIn; }
    int keyboardHeight() const { return m_keyboardHeight; }
    bool hasTrackpad() const;
    bool hasTouchKeyboard() const { return m_settings.value("touchKeyboard", false).toBool(); }

    // Starts the engine once the web view's size in pixels is known.
    Q_INVOKABLE void startEngine(int width, int height);
    Q_INVOKABLE void restartEngine();

    Q_INVOKABLE void open(const QString &input);
    Q_INVOKABLE void back();
    Q_INVOKABLE void forward();
    Q_INVOKABLE void reload();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void home();
    Q_INVOKABLE QString homeUrl() const;
    Q_INVOKABLE QString searchUrl(const QString &query) const;
    Q_INVOKABLE bool looksLikeAddress(const QString &input) const;

    // Bookmarks, then history, matching what is typed in the address bar.
    Q_INVOKABLE QVariantList suggest(const QString &text) const;

    // A key the page should get: Cascades' KeyEvent.key, or the key code
    // for one the Q10 cut to its low byte.
    Q_INVOKABLE void sendKey(int key);
    // Text typed into the page's focused text box.
    Q_INVOKABLE void typeText(const QString &text);
    // Clipboard text into the focused field of the page.
    Q_INVOKABLE void paste();
    // A swipe on the trackpad (Q20), in its units, or on the touch keyboard
    // (Passport), in screen pixels. No default argument: moc would add a
    // two-argument clone, and QML1 mis-picked between such twins on Harmattan.
    Q_INVOKABLE void scrollPage(double dx, double dy, bool pixels);
    // The finger left the trackpad or the touch keyboard: the page glides on
    // and slows down, as after a flick on the screen.
    Q_INVOKABLE void endScroll();
    Q_INVOKABLE void noteTouchKeyboard();

    // The trackpad as a pointer (Q20): Screen's own cursor moves over the page
    // and its moves and presses reach the page as mouse events. Blocked while a
    // menu, sheet or dialog covers the page, or the engine is not running.
    Q_INVOKABLE void setPointerBlocked(bool blocked);
    Q_INVOKABLE void syncTrackpadPointer();

    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void copySelection();
    Q_INVOKABLE void searchSelection();

    Q_INVOKABLE void find(const QString &text, bool backwards);
    Q_INVOKABLE void stopFind();

    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void copyUrl();
    Q_INVOKABLE void addBookmark();
    Q_INVOKABLE void removeBookmark(const QString &url);
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE void clearCookies();

    // A picture of the page for Cascades to show while the engine window is
    // hidden under a menu, a dialog or the address; answered by snapshotReady,
    // with snapshotImage set if ok.
    Q_INVOKABLE void snapshot();

    // The stock bars, drawn by Cascades under the page's window (view, its
    // ForeignWindowControl): heights in pixels of the title strip, the slim
    // bar (always there) and the full bar. showBars slides the full bar and
    // the title strip in or out (barsIn, titleIn) and clips the page's
    // window in step, so they show where it no longer is.
    Q_INVOKABLE void setBarHeights(int title, int slim, int full);
    Q_INVOKABLE void showBars(QObject *view, bool bars, bool title, bool animate);
    // The bars raised by this many pixels (above the on-screen keyboard),
    // the page's window clipped to match.
    Q_INVOKABLE void liftBars(int pixels);

    // The page's login prompt (loginAsked) is answered here; with provide
    // false it is cancelled.
    Q_INVOKABLE void answerLogin(bool provide, const QString &user, const QString &password);

    // The system's file picker for a page's file field (filesAsked); the files
    // chosen go to the field, and filePickerClosed ends it either way.
    Q_INVOKABLE void openFilePicker(bool multiple);

    // The engine's output and the app's own lines about it.
    Q_INVOKABLE QString logPath() const;
    Q_INVOKABLE QString logTail() const;

    Q_INVOKABLE QVariant setting(const QString &key) const;
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);

signals:
    void pageChanged();
    void loadingChanged();
    void historyChanged();
    void engineStateChanged();
    void bookmarksChanged();
    void bookmarkedChanged();
    void progressChanged();
    // A file:// address of the page's picture, or empty when there is none.
    void snapshotReady(bool ok);
    void restartNeededChanged();
    void selectionChanged();
    void editingChanged();
    void searchChanged();
    void message(const QString &text);
    void pageTouched();
    // A long press on a link and/or an image; empty when not that kind.
    void contextMenu(const QString &link, const QString &linkText, const QString &image);
    void findResult(bool found, int count);
    // The page scrolled down (the bars give way) or back up.
    void pageScrolled(bool down);
    void iconChanged();
    void barsMoved();
    void swipedDown();
    void keyboardHeightChanged();
    void hasTouchKeyboardChanged();
    // The page called alert(); its site (host) and message.
    void jsAlert(const QString &site, const QString &text);
    // A server asks for a user name and password: its site (host) and realm.
    void loginAsked(const QString &site, const QString &realm);
    // A page's file field wants files.
    void filesAsked(bool multiple);
    void filePickerClosed();

private slots:
    void launchIfIdle();
    void engineFinished(int exitCode, QProcess::ExitStatus status);
    void engineError(QProcess::ProcessError error);
    void probeEngine();
    void targetsListed(const QVariantList &targets);
    void attached();
    void detached();
    void replied(int id, const QString &method, const QVariantMap &result);
    void failed(int id, const QString &method, const QString &message);
    void protocolEvent(const QString &method, const QVariantMap &params);
    void refreshHistory();
    void invoked(const bb::system::InvokeRequest &request);
    void creepProgress();
    void snapshotTimedOut();
    void appVisible();
    void appHidden();
    void swipeFromTop();
    void stepBars();
    void glide();
    void fetchForDownload(const QString &id, const QString &url);
    void downloadsLog(const QString &line) { log("downloads: " + line); }
    void loginRequested(const QString &requestId, const QString &origin, const QString &realm);
    void filesPicked(const QStringList &files);
    void pointerLog(const QString &line) { log(line); }
    void sendPointerMove();
    void systemPointer(int x, int y, int buttons);

private:
    // content_shell dies at once on SIGTERM and loses what it has not written yet (cookies go to disk in
    // batches, about every 30 s). Page.close closes the page as its window would be, and content_shell
    // quits in order when its last window closes (Browser.close is Chrome's, not in this engine: "wasn't
    // found"). Terminate and kill are for an engine that does not close itself.
    void stopEngine();
    void launch();
    void setEngineState(const QString &state);
    void setLoading(bool loading);
    void setKeepAwake(bool keepAwake);
    void navigate(const QString &url);
    void pageEvent(const QVariantMap &event);
    int evaluate(const QString &expression, const QString &purpose);
    void keyEvent(const QString &type, const QVariantMap &fields);
    void wheel(double dx, double dy);
    void applySwipe();
    void applyMobileView();
    void setProgress(double progress);
    void rememberPage();
    void setPageClip(int top, int bottom);
    bool grabPage();
    screen_buffer_t snapshotBuffer(screen_context_t context);
    bool setSnapshot(const bb::ImageData &image);
    void saveIcon(const QString &dataUrl);
    void setIcon(const QString &icon);
    void readSaved(const QString &id, const QString &stream);
    QString fixUp(const QString &input) const;
    QString engineDir() const;
    void log(const QString &line) const;
    void event(bps_event_t *event);
    QStringList engineArguments(const QString &startUrl) const;
    double cssPerWindowPixel() const;
    screen_window_t pointerView(int size[2], int origin[2]);
    void startCursor();
    void stopCursor();
    void pointerEvent(const QString &type, const QString &button, int buttons);

    History *m_history;
    Downloads *m_downloads;
    QSettings m_settings;
    QProcess *m_engine;
    DevTools *m_devtools;
    QString m_pageScript;
    QTimer m_startTimer;
    QTimer m_probe;
    QTimer m_historyTimer;
    int m_probeAttempts;
    int m_port;
    int m_width;
    int m_height;
    double m_zoom;  // the page zoom the running engine started with
    int m_renderWidth;
    int m_renderHeight;
    screen_pixmap_t m_snapshotPixmap;
    screen_context_t m_snapshotContext;
    int m_snapshotWidth;
    int m_snapshotHeight;
    bool m_stopping;
    QElapsedTimer m_stopClock;
    bool m_restartNeeded;

    QString m_engineState;
    QString m_url;
    QString m_title;
    QString m_pendingUrl;
    QString m_mainFrameId;
    bool m_loading;
    int m_historyIndex;
    QVariantList m_historyIds;

    bool m_selecting;
    QString m_selectionText;
    bool m_editing;
    QString m_fieldKind, m_fieldEnter;
    QMap<int, QString> m_evaluations;
    QMap<int, QStringList> m_saves;   // "Save image" calls: {download id, stream}

    double m_progress;
    QTimer m_progressTimer;
    int m_snapshotId;
    QVariant m_snapshotImage;   // a bb::cascades::Image
    QTimer m_snapshotTimer;

    bb::UIToolkitSupport *m_toolkit;

    QPointer<QObject> m_pageView;
    int m_titleHeight, m_slimHeight, m_fullHeight, m_barsLift;
    double m_barsIn, m_titleIn, m_barsFrom, m_titleFrom, m_barsTo, m_titleTo;
    QElapsedTimer m_appClock;
    QElapsedTimer m_barsClock;
    QTimer m_barsTimer;
    bool m_keyboardShown;
    int m_keyboardHeight;

    // Trackpad and touch-keyboard swipes: their speed in wheel pixels per ms,
    // and the glide after the finger lifts.
    QElapsedTimer m_scrollClock;
    QTimer m_glideTimer;
    double m_scrollVX, m_scrollVY;

    // The content blocklist (blocklist.txt, tools/fetch-blocklist.py) works in
    // its own thread, on its own DevTools connection.
    QThread m_worker;
    Blocker *m_blocker;
    QString m_authRequestId;   // the login prompt on screen, empty when none
    bb::cascades::pickers::FilePicker *m_filePicker;
    int m_fileNodeId;          // the file field that asked
    bool m_keepAwake;
    QString m_icon;
    int m_iconCount;

    // The trackpad's pointer, in window pixels inside the engine's window.
    SystemCursor *m_cursor;
    double m_pointerX, m_pointerY;   // -1 until first used
    QTimer m_pointerMoveTimer;       // coalesces moves into one mouseMoved
    bool m_pointerBlocked;
    bool m_pointerPressed;
    int m_clipTop, m_clipBottom;     // the part of the page the bars cover
};

#endif
