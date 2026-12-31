# Builds the Qwt library for Android.
#
# Qwt gives its library the internal name libqwt.so.6.2. Android packages only
# contain files that end with .so, so the app would not find Qwt and could not
# start. Therefore the internal name is replaced by the real file name.

# the names of the source files are relative to this folder
VPATH += $$PWD/../qwt-lib/src
INCLUDEPATH += $$PWD/../qwt-lib/src

include(../qwt-lib/src/src.pro)

DESTDIR = $$OUT_PWD/lib

QMAKE_LFLAGS -= -Wl,-soname,$${QWT_SONAME}
QMAKE_LFLAGS += -Wl,-soname,libqwt_$${ANDROID_TARGET_ARCH}.so

# the header files are not needed in the package
INSTALLS -= headers
