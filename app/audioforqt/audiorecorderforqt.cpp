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

#include "audiorecorderforqt.h"
#include <QTimer>
#include <assert.h>
#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QPermissions>
#endif
#include <qdebug.h>

#include "core/system/log.h"

#include "dialogs/donotshowagainmessagebox.h"
#include "implementations/settingsforqt.h"

AudioRecorderForQt::AudioRecorderForQt(QObject *parent)
    : AudioInterfaceForQt(AudioMode::Input, parent), mAudioInput(nullptr) {}

AudioRecorderForQt::~AudioRecorderForQt() {}

QAudio::Error AudioRecorderForQt::createDevice(const QAudioFormat &format,
                                               const QAudioDevice &info,
                                               int bufferSizeMS) {
  Q_UNUSED(bufferSizeMS);

  mAudioInput = new QAudioSource(info, format);
  if (mAudioInput->error() != QAudio::NoError) {
    LogE("Error creating QAudioSource with error %d", mAudioInput->error());
    return mAudioInput->error();
  }

  LogI("Initialized Qt audio recorder using device: %s",
       getDeviceName().c_str());

  return mAudioInput->error();
}

void AudioRecorderForQt::exit() {
  stop();
  if (mAudioInput) {
    mAudioInput->reset();
    delete mAudioInput;
    mAudioInput = nullptr;
  }

  LogI("Qt audio recorder closed.");
}

#ifdef Q_OS_ANDROID
bool AudioRecorderForQt::hasMicrophonePermission() {
  const QMicrophonePermission permission;
  switch (qApp->checkPermission(permission)) {
  case Qt::PermissionStatus::Granted:
    return true;
  case Qt::PermissionStatus::Denied:
    LogW("The user has not allowed the use of the microphone.");
    return false;
  case Qt::PermissionStatus::Undetermined:
    break;
  }

  // Ask only once at a time, and start the recorder after the answer
  if (!mPermissionRequested) {
    mPermissionRequested = true;
    qApp->requestPermission(permission, this, [this](const QPermission &p) {
      mPermissionRequested = false;
      if (p.status() == Qt::PermissionStatus::Granted) start();
    });
  }
  return false;
}
#endif

void AudioRecorderForQt::start() {
  LogI("Start Qt audio input device") if (not mAudioInput) {
    LogI("Audio input device was not created and thus cannot be started.");
    return;
  }
#ifdef Q_OS_ANDROID
  if (!hasMicrophonePermission()) return;
#endif
  if (!mPCMDevice.isOpen()) {
    if (!mPCMDevice.open(QIODevice::WriteOnly)) {
      LogE("Could not open io device");
    } else {
      mAudioInput->start(&mPCMDevice);
      if (mAudioInput->error() != QAudio::NoError) {
        qWarning() << "Error opening QAudioOutput with error "
                   << mAudioInput->error();
      }
    }
  }
  if (isSuspended()) {
    mAudioInput->suspend();
  }
}

void AudioRecorderForQt::stop() {
  LogI("Stop Qt audio device");
  if (!mAudioInput)
    return;
  mAudioInput->stop();
  mPCMDevice.close();
}

void AudioRecorderForQt::suspendChanged(bool v) {
  if (mAudioInput) {
    if (v) {
      mAudioInput->suspend();
    } else {
      mAudioInput->resume();
    }
  }
}

void AudioRecorderForQt::setGain(double volume) {
  if (mAudioInput) {
    mAudioInput->setVolume(volume);
  }
}

double AudioRecorderForQt::getGain() const {
  if (mAudioInput) {
    return mAudioInput->volume();
  }
  return 1;
}
