TEMPLATE = subdirs

include(../entropypianotuner_config.pri)

# note: double sub dirs are required to disable conflict with system
#       library headers (e.g. linux systems)

fftw3 {
    !contains(EPT_THIRDPARTY_CONFIG, system_fftw3) {
        SUBDIRS += fftw3
    }
}

!contains(EPT_THIRDPARTY_CONFIG, system_qwt):SUBDIRS += qwt-lib
