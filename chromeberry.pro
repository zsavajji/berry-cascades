# A plain executable, as the entry point; cascades10.prf would make a
# release build a shared library for the Cascades launcher instead.
TEMPLATE = app
TARGET = chromeberry
CONFIG += qt warn_on release
QT += declarative network
QT -= gui
LIBS += -lbbcascades -lbbcascadespickers -lbbdata -lbbsystem -lbb -lbbutility -lbbdevice -lscreen -lbps
QMAKE_LFLAGS += -Wl,-rpath-link,$${QNX_DIR}/$${QNX_CPUDIR}/usr/lib/qt4/lib
QMAKE_CXXFLAGS += -Wno-psabi -fstack-protector-strong
# Every BB10 CPU has NEON; the snapshot's pixel swap uses it.
QMAKE_CXXFLAGS += -mfpu=neon
DEFINES += _FORTIFY_SOURCE=2
# gcc 4.8.3 and C++11 instead of the spec's default, gcc 4.6.3. 4.8.3 ships
# in the same SDK with GNU libstdc++ only, and Qt and Cascades are built
# against Dinkumware (libcpp.so.4): so its _cpp variant compiles (Dinkumware's
# headers) and 4.6.3's libcpp links, one standard library in the process.
# gnu++11, not c++11: strict ISO hides POSIX calls.
QMAKE_CC = qcc -V4.8.3,gcc_ntoarmv7le
QMAKE_CXX = qcc -V4.8.3,gcc_ntoarmv7le_cpp
QMAKE_LINK = $$QMAKE_CXX
QMAKE_CXXFLAGS += -std=gnu++11
LIBS += -L$$(QNX_TARGET)/armle-v7/lib/gcc/4.6.3 -lcpp

SOURCES += src/main.cpp src/browser.cpp src/devtools.cpp src/downloads.cpp src/history.cpp src/blocker.cpp
HEADERS += src/browser.h src/devtools.h src/downloads.h src/history.h src/blocker.h

DESTDIR = app
OBJECTS_DIR = obj
MOC_DIR = moc
