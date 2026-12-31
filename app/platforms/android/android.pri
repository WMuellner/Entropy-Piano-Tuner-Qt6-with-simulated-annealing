
DISTFILES += \
    $$EPT_ANDROID_PACKAGE_SOURCE_DIR/AndroidManifest.xml \
    $$EPT_ANDROID_PACKAGE_SOURCE_DIR/src/org/uniwue/tp3/TunerApplication.java \
    $$EPT_ANDROID_PACKAGE_SOURCE_DIR/src/org/uniwue/tp3/DocumentFolder.java \
    $$EPT_ANDROID_PACKAGE_SOURCE_DIR/src/org/uniwue/tp3/midi/QAndroidMidiInterface.java \

HEADERS += \
    $$PWD/androidplatformtools.h \
    $$PWD/androidnativewrapper.h \
    $$PWD/filenamelabel.h \
    $$PWD/folderfiledialog.h \
    $$PWD/numberpad.h \
    $$PWD/touchkeyboard.h

SOURCES += \
    $$PWD/androidplatformtools.cpp \
    $$PWD/androidnativewrapper.cpp \
    $$PWD/filenamelabel.cpp \
    $$PWD/folderfiledialog.cpp \
    $$PWD/numberpad.cpp \
    $$PWD/touchkeyboard.cpp

# location of the android package files
ANDROID_PACKAGE_SOURCE_DIR = $$EPT_ANDROID_PACKAGE_SOURCE_DIR

# USB MIDI driver used by qtmidi. It is copied into the package folder when the
# app is deployed. The Java part of qtmidi is in src/org/uniwue/tp3/midi.
QTMIDI_ANDROID_DIR = $$EPT_ROOT_DIR/qtmidi/qtmidi/plugins/android/jar
qtmidi_driver.files = $$files($$QTMIDI_ANDROID_DIR/libs/*.aar)
qtmidi_driver.path = /libs
INSTALLS += qtmidi_driver
