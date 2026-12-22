#include "audiointerface.h"
#include "recorder/audiorecorder.h"

void AudioInterface::suspend(bool v)
{
    if (mSuspended != v) {
        mSuspended = v;
        suspendChanged(v);
        if (AudioRecorder *recorder = dynamic_cast<AudioRecorder*>(getDevice())) {
            recorder->setMuted(v);
        }
    }
}

void AudioInterface::resume(bool v)
{
    suspend(!v);
}

