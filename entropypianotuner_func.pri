include($$PWD/entropypianotuner_config.pri)

# Qt for Android appends the architecture to the name of each library
android:EPT_LIB_SUFFIX = _$${ANDROID_TARGET_ARCH}
else:EPT_LIB_SUFFIX =

defineReplace(declareStaticLibrary) {
    libname = $$1

    TEMPLATE = lib
    CONFIG += staticlib c++11 noqt
    CONFIG -= qt
    DESTDIR = $$EPT_THIRDPARTY_OUT_DIR

    !isEmpty(libname) {
        SOURCES += $${libname}.cpp
        HEADERS += $${libname}.h
    }

    linux-g++*:!android {
        QMAKE_CXXFLAGS_DEBUG += -D_GLIBCXX_DEBUG -Wall -Werror -Wpedantic
    }

    export(TEMPLATE)
    export(CONFIG)
    export(DESTDIR)
    export(SOURCES)
    export(HEADERS)
    export(QMAKE_CXXFLAGS_DEBUG)

    return(true)
}

defineReplace(declareSharedLibrary) {
    libname = $$1

    TEMPLATE = lib

    # static or shared lib
    contains(EPT_CONFIG, allstatic) {
        CONFIG += staticlib
    } else {
        CONFIG += dll

    }

    CONFIG += c++11 noqt
    CONFIG -= qt

    DESTDIR = $$EPT_THIRDPARTY_OUT_DIR

    !isEmpty(libname) {
        SOURCES += $${libname}.cpp
        HEADERS += $${libname}.h
    }

    linux-g++*:!android {
        QMAKE_CXXFLAGS_DEBUG += -D_GLIBCXX_DEBUG -Wall -Werror -Wpedantic
    }

    export(TEMPLATE)
    export(CONFIG)
    export(DESTDIR)
    export(SOURCES)
    export(HEADERS)
    export(QMAKE_CXXFLAGS_DEBUG)

    return(true)
}

defineReplace(depends_core) {
    !contains(EPT_CONFIG, static_core) {
        android:ANDROID_EXTRA_LIBS += $$EPT_CORE_OUT_DIR/libcore$${EPT_LIB_SUFFIX}.so
        win32:DLLS += $$EPT_CORE_OUT_DIR/core.dll
    }


    LIBS += -L$$EPT_CORE_OUT_DIR
    LIBS += -lcore$${EPT_LIB_SUFFIX}

    INCLUDEPATH += $$EPT_CORE_DIR

    export(DLLS)
    export(INCLUDEPATH)
    export(LIBS)
    export(ANDROID_EXTRA_LIBS)

    return(true)
}

defineReplace(depends_fftw3) {
    fftw3 {
        contains(EPT_THIRDPARTY_CONFIG, system_fftw3) {
            LIBS += -lfftw3
        } else {
            include($$EPT_THIRDPARTY_DIR/fftw3/fftw3_export.pri)
            INCLUDEPATH += $$FFTW_INCLUDE_PATHS
            LIBS += $$FFTW_LIB_PATH $$FFTW_EXTERN_LIBS
        }

        # copy dlls or shared library
        contains(EPT_THIRDPARTY_CONFIG, system_fftw3) {
        } else:contains(FFTW_LIB_MODE_CONFIG, staticlib) {
        } else {
            win32 {
                DLLS += $$FFTW_DESTDIR/libfftw3.dll
            } else:android {
                ANDROID_EXTRA_LIBS += $$FFTW_DESTDIR/libfftw3$${EPT_LIB_SUFFIX}.so
            } else:linux {
                DLLS += $$FFTW_DESTDIR/libfftw3.so
            }
        }
    }

    export(INCLUDEPATH)
    export(LIBS)
    export(DLLS)
    export(ANDROID_EXTRA_LIBS)

    return(true)
}

defineReplace(depends_qwt) {
    contains(EPT_THIRDPARTY_CONFIG, system_qwt) {
        CONFIG += qwt
    } else {
        INCLUDEPATH += $$EPT_THIRDPARTY_DIR/qwt-lib/src
        LIBS += -L$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib
    }

    win32 {
        # if only Qwt depends on OpenGL the module will not get copied
        CONFIG(debug, debug|release){
            LIBS += -L$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib/lib -lqwtd
            DLLS += $$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib/lib/qwtd.dll
            DLLS += $$(QTDIR)/bin/Qt6OpenGLd.dll
        } else {
            LIBS += -L$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib/lib -lqwt
            DLLS += $$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib/lib/qwt.dll
            DLLS += $$(QTDIR)/bin/Qt6OpenGL.dll
        }
    } else:macx {
        # use framework on mac
        LIBS += -F$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib -framework qwt
    } else:android {
        LIBS += -L$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib-pro/lib -lqwt$${EPT_LIB_SUFFIX}
        ANDROID_EXTRA_LIBS += \
            $$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib-pro/lib/libqwt$${EPT_LIB_SUFFIX}.so
        # Qt modules used by Qwt, otherwise they are missing in the package
        QT += svg opengl openglwidgets printsupport
        export(QT)
    } else:!contains(EPT_THIRDPARTY_CONFIG, system_qwt) {
        LIBS += -lqwt
        DLLS += "$$EPT_ROOT_OUT_DIR/thirdparty/qwt-lib/libqwt.so*"
    } else {
        LIBS += -lqwt-qt6
    }


    DEFINES += QWT_DLL

    export(INCLUDEPATH)
    export(LIBS)
    export(DEFINES)
    export(DLLS)
    export(ANDROID_EXTRA_LIBS)
    export(CONFIG)

    return(true)
}

defineReplace(depends_qtmidi) {
    INCLUDEPATH += $$EPT_ROOT_DIR/qtmidi
	LIBS += -L$$EPT_ROOT_OUT_DIR/qtmidi/qtmidi/lib -lqtmidi$${EPT_LIB_SUFFIX}
    win32:LIBS += -lwinmm
    export(INCLUDEPATH)
    export(LIBS)
    return(true)
}
