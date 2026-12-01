#include "pointer.h"

#include <errno.h>
#include <string.h>

SystemCursor::SystemCursor(screen_window_t appWindow, const QByteArray &group, int width, int height,
                           const int page[5], QObject *parent)
    : QThread(parent)
    , m_appWindow(appWindow)
    , m_group(group)
    , m_width(width)
    , m_height(height)
    , m_stop(0)
{
    for (int i = 0; i < 5; ++i)
        m_page[i] = page[i];
}

// The thread must end before the object goes.
SystemCursor::~SystemCursor()
{
    stop();
    wait(1000);
}

namespace {

// A window over the page that takes the cursor's (pointer) events. ALWAYS:
// hit even where transparent; NO_FOCUS: never takes the keyboard; CONTINUE:
// the windows under it (the engine's) still get each event, so touches still
// reach the page natively and ours only reads them. (Build 86: POINTER_BRUSH
// over NEVER did not work, the brush clip properties fail on 10.3.3.)
screen_window_t catcher(screen_context_t context, const QByteArray &group, const int page[5],
                        int transparency, int z, QString *codes)
{
    screen_window_t window = 0;
    const int format = SCREEN_FORMAT_RGBA8888;
    const int usage = SCREEN_USAGE_NATIVE | SCREEN_USAGE_WRITE;
    const int sensitivity = SCREEN_SENSITIVITY_MASK_ALWAYS | SCREEN_SENSITIVITY_MASK_NO_FOCUS
                          | SCREEN_SENSITIVITY_MASK_CONTINUE;
    const int shown = 1;
    int r[12];
    int n = 0;
    r[n++] = screen_create_window_type(&window, context, SCREEN_CHILD_WINDOW);
    r[n++] = screen_join_window_group(window, group.constData());
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_FORMAT, &format);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_USAGE, &usage);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_TRANSPARENCY, &transparency);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_SENSITIVITY, &sensitivity);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_POSITION, page);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_SIZE, page + 2);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_BUFFER_SIZE, page + 2);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_ZORDER, &z);
    r[n++] = screen_set_window_property_iv(window, SCREEN_PROPERTY_VISIBLE, &shown);
    r[n++] = screen_create_window_buffers(window, 1);
    screen_buffer_t buffer = 0;
    int posted = -1;
    if (screen_get_window_property_pv(window, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&buffer) == 0 && buffer) {
        // Fully transparent: zero every pixel before the one post.
        unsigned char *pixels = 0;
        int stride = 0;
        screen_get_buffer_property_pv(buffer, SCREEN_PROPERTY_POINTER, (void **)&pixels);
        screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_STRIDE, &stride);
        if (pixels && stride > 0)
            memset(pixels, 0, stride * page[3]);
        const int rect[4] = {0, 0, page[2], page[3]};
        posted = screen_post_window(window, buffer, 1, rect, 0);
    }
    for (int i = 0; i < n; ++i)
        *codes += QString("%1 ").arg(r[i]);
    *codes += QString("post %1").arg(posted);
    return window;
}

}  // namespace

void SystemCursor::run()
{
    screen_context_t context = 0;
    if (screen_create_context(&context, SCREEN_APPLICATION_CONTEXT) != 0) {
        emit log(QString("pointer: system cursor: no context (errno %1)").arg(errno));
        return;
    }
    const int size[2] = {m_width, m_height};
    screen_window_t window = m_appWindow;

    // The catcher: never drawn (DISCARD), over the page, above the engine.
    // Build 87: Screen hit-tests it all the same, and a transparent one is not needed.
    QString catcherCodes;
    screen_window_t catcherWindow = catcher(context, m_group, m_page, SCREEN_TRANSPARENCY_DISCARD,
                                            m_page[4] + 2, &catcherCodes);

    screen_session_t session = 0;
    errno = 0;
    const int created = screen_create_session_type(&session, context, SCREEN_EVENT_JOG);
    const int createErrno = errno;
    int readMode = -1;
    if (created == 0 && session) {
        const int position[2] = {0, 0};
        const int mode = SCREEN_INPUT_MODE_POINTER;
        const int cursor = SCREEN_CURSOR_SHAPE_ARROW;   // the shapes the page asks for are not shown here
        int r[5];
        r[0] = screen_set_session_property_pv(session, SCREEN_PROPERTY_WINDOW, (void **)&window);
        r[1] = screen_set_session_property_iv(session, SCREEN_PROPERTY_POSITION, position);
        r[2] = screen_set_session_property_iv(session, SCREEN_PROPERTY_SIZE, size);
        r[3] = screen_set_session_property_iv(session, SCREEN_PROPERTY_MODE, &mode);
        r[4] = screen_set_session_property_iv(session, SCREEN_PROPERTY_CURSOR, &cursor);
        screen_flush_context(context, 0);
        screen_get_session_property_iv(session, SCREEN_PROPERTY_MODE, &readMode);
        emit log(QString("pointer: system cursor: catcher at %1,%2 %3x%4 above z %5 (rc %6),"
                         " jog session rc %7 %8 %9 %10 %11, reads mode %12")
                     .arg(m_page[0]).arg(m_page[1]).arg(m_page[2]).arg(m_page[3]).arg(m_page[4]).arg(catcherCodes)
                     .arg(r[0]).arg(r[1]).arg(r[2]).arg(r[3]).arg(r[4]).arg(readMode));
    } else {
        emit log(QString("pointer: system cursor: jog session create rc %1 errno %2").arg(created).arg(createErrno));
    }
    const bool on = readMode == SCREEN_INPUT_MODE_POINTER;
    if (!on)
        emit log("pointer: system cursor: pointer mode is not in effect");

    screen_event_t event = 0;
    screen_create_event(&event);
    while (on && !m_stop) {
        // Wakes at least every 100 ms for the stop.
        if (screen_get_event(context, event, 100000000ULL) != 0)
            continue;
        int type = SCREEN_EVENT_NONE;
        screen_get_event_property_iv(event, SCREEN_PROPERTY_TYPE, &type);
        if (type != SCREEN_EVENT_POINTER)
            continue;
        int position[2] = {-1, -1}, buttons = 0;
        screen_get_event_property_iv(event, SCREEN_PROPERTY_POSITION, position);
        screen_get_event_property_iv(event, SCREEN_PROPERTY_BUTTONS, &buttons);
        // The catcher's coordinates are the page's: back to the app window's.
        emit pointer(m_page[0] + position[0], m_page[1] + position[1], buttons);
    }
    if (event)
        screen_destroy_event(event);
    if (session)
        screen_destroy_session(session);
    screen_destroy_window(catcherWindow);
    screen_flush_context(context, 0);
    screen_destroy_context(context);
    emit log("pointer: system cursor: session ended");
}
