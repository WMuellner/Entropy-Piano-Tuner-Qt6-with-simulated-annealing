/*****************************************************************************
 * Copyright 2016 Haye Hinrichsen, Christoph Wick
 *
 * This file is part of Entropy Piano Tuner.
 *
 * Entropy Piano Tuner is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * Entropy Piano Tuner is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * Entropy Piano Tuner. If not, see http://www.gnu.org/licenses/.
 *****************************************************************************/

#include "audioplayerforqt.h"

#include <QDebug>

#include "core/system/log.h"

#include "implementations/settingsforqt.h"

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor, starting a Qt-thread
/// \param parent : Qt object to which the audio player belongs
///////////////////////////////////////////////////////////////////////////////

AudioPlayerForQt::AudioPlayerForQt(QObject *parent)
    : AudioInterfaceForQt(AudioMode::Output, parent), mAudioSink(nullptr) {}

//-----------------------------------------------------------------------------
//                    Initialize the Qt-Player thread
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Initialize the AudioPlayerForQt
///
/// This function starts an indpendent Qt-compatible thread in which the
/// audio device is instantiated and started.
///////////////////////////////////////////////////////////////////////////////

QAudio::Error AudioPlayerForQt::createDevice(const QAudioFormat &format,
                                             const QAudioDevice &info,
                                             int bufferSizeMS) {
  // Open the audio output stream
  mAudioSink = new QAudioSink(info, format);
  QObject::connect(mAudioSink, SIGNAL(stateChanged(QAudio::State)), this,
                   SLOT(stateChanged(QAudio::State)));
  if (mAudioSink->error() != QAudio::NoError) {
    LogE("Error opening QAudioSink with error %d", mAudioSink->error());
    return mAudioSink->error();
  }

  // set volume
  mAudioSink->setVolume(1);

  // Specify the size of the Qt-internal buffer
  const int bufferSize = format.bytesForDuration(bufferSizeMS * 1000);
  mAudioSink->setBufferSize(bufferSize);
  if (mAudioSink->error() != QAudio::NoError) {
    LogE("Error opening QAudioSink with error %d", mAudioSink->error());
    return mAudioSink->error();
  }

  return mAudioSink->error();
}

//-----------------------------------------------------------------------------
//                    Exit from the Qt-Player thread
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief  Exit from the AudioPlayerForQt
///
/// Register the execution thread of the audio player for termination.
/// Wait in idle state until the thread has terminated.
///////////////////////////////////////////////////////////////////////////////

void AudioPlayerForQt::exit() {
  stop();
  if (mAudioSink) {
    mAudioSink->reset();
    delete mAudioSink;
    mAudioSink = nullptr;
  }

  LogI("Qt audio player closed.");
}

void AudioPlayerForQt::start() {
//  LogI("AudioPlayerForQt: QT audio device started");
  if (not mAudioSink) {
    LogI("AudioPlayerForQt: Audio device was not created and thus cannot be started.");
    return;
  }
  if (!mPCMDevice.isOpen()) {
    if (!mPCMDevice.open(QIODevice::ReadOnly)) {
      LogE("AudioPlayerForQt: Could not open io device");
      return;
    }
  }
  // While muted the sink stays silent, even a short start would be audible.
  // suspendChanged() starts it as soon as the speaker is switched on again.
  if (isSuspended()) {
    return;
  }
  if (mAudioSink->state() == QAudio::StoppedState) {
    mAudioSink->start(&mPCMDevice);
  } else if (mAudioSink->state() == QAudio::IdleState) {
    mAudioSink->stop();
    mAudioSink->start(&mPCMDevice);
  } else if (mAudioSink->state() == QAudio::SuspendedState) {
    mAudioSink->resume();
  }
}

void AudioPlayerForQt::stop() {
//  LogI("AudioPlayerForQt: Stop Qt audio device");
  if (not mAudioSink)
    return;
  mAudioSink->stop();
  mPCMDevice.close();
}

void AudioPlayerForQt::suspendChanged(bool v) {
//  LogI("AudioPlayerForQt: suspendChanges");
  if (mAudioSink) {
    if (v) {
      mAudioSink->suspend();
    } else {
      start();
    }
  }
}

void AudioPlayerForQt::setGain(double gain) {
  if (mAudioSink) {
    mAudioSink->setVolume(gain);
  }
}

double AudioPlayerForQt::getGain() const {
  if (mAudioSink) {
    return mAudioSink->volume();
  }
  return 1;
}


void AudioPlayerForQt::errorString(QString s) {
  LogE("Error in QtAudioManager: %s", s.toStdString().c_str());
}

void AudioPlayerForQt::stateChanged(QAudio::State state) {
  qDebug() << "Audio player state changed: " << state;
}

