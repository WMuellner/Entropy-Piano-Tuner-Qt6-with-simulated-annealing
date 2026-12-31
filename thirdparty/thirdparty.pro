TEMPLATE = subdirs

include(../entropypianotuner_config.pri)

# note: double sub dirs are required to disable conflict with system
#       library headers (e.g. linux systems)

fftw3 {
    !contains(EPT_THIRDPARTY_CONFIG, system_fftw3) {
        SUBDIRS += fftw3
    }
}

!contains(EPT_THIRDPARTY_CONFIG, system_qwt) {
    # Android needs its own project file, see the comment there
    android {
        SUBDIRS += qwt
        qwt.file = qwt-lib-pro/qwt-android.pro
    } else {
        SUBDIRS += qwt-lib
    }
}
