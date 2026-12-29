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

//=============================================================================
//                              Piano-Manager
//=============================================================================

#include "pianomanager.h"

#include <iostream>

#include "../system/eptexception.h"
#include "../messages/messagehandler.h"
#include "../messages/messagefinalkey.h"
#include "../messages/messagemodechanged.h"
#include "../messages/messagekeyselectionchanged.h"
#include "../messages/messagechangetuningcurve.h"
#include "../messages/messageprojectfile.h"
#include "../messages/messagekeydatachanged.h"
#include "../messages/messagepitchmeasurement.h"
#include "../calculation/stretchcurve.h"
#include "../adapters/modeselectoradapter.h"
#include "../piano/key.h"

std::unique_ptr<PianoManager> PianoManager::THE_ONE_AND_ONLY;

//-----------------------------------------------------------------------------
//			                      Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor, resets member variables.
///////////////////////////////////////////////////////////////////////////////

PianoManager::PianoManager() :
    mPiano(),
    mSelectedKey(-1),
    mForcedRecording(false),
    mOperationMode(OperationMode::MODE_IDLE)
{
    EptAssert(!THE_ONE_AND_ONLY, "Constructor may only be called once!");
    THE_ONE_AND_ONLY.reset(this);
}


//-----------------------------------------------------------------------------
//			                   Reset recording
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Reset all recorded keys and send a message to redraw all elements.
///
/// This function is called by selecting the menu entry "Reset recording".
/// Its action depends on the operation mode: In the idle and recording mode
/// all key-related data is cancelled. In the calculation the tuning curve
/// is set to zero (ET). In the tuning mode the measured tuning levels are
/// cancelled.
///////////////////////////////////////////////////////////////////////////////

void PianoManager::resetPitches()
{
    switch (mOperationMode)
    {
    case MODE_IDLE:
    case MODE_RECORDING:
        mPiano.getKeyboard().clearAllKeys();
        break;
    case MODE_CALCULATION:
        mPiano.getKeyboard().clearComputedPitches();
        mPiano.getKeyboard().clearOverpulls();
        break;
    case MODE_TUNING:
        mPiano.getKeyboard().clearTunedPitches();
        mPiano.getKeyboard().clearOverpulls();
        break;
    default:
        break;
    }
    MessageHandler::send(Message::MSG_CLEAR_RECORDING);
}


//-----------------------------------------------------------------------------
//                 Pianos that are far away from the concert pitch
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Set the pitch at which the piano was found and the new concert pitch
/// \param measuredPitch : Measured frequency of A4 in Hz
/// \param concertPitch : Frequency in Hz to which A4 shall be tuned
///////////////////////////////////////////////////////////////////////////////

void PianoManager::setPitch (double measuredPitch, double concertPitch)
{
    mPiano.setConcertPitch(concertPitch);
    mPiano.setMeasuredPitch(measuredPitch);
    // small offsets do not matter, do not store them
    if (not mPiano.hasPitchOffset()) mPiano.setMeasuredPitch(0);
    MessageHandler::send<MessageProjectFile>(MessageProjectFile::FILE_EDITED, mPiano);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Set a typical tuning curve that does not need any recordings
///
/// The curve is computed with the inharmonicity of an average upright piano
/// (Piano::getExpectedInharmonicity). It is not accurate enough for the final
/// tuning, but good enough for a rough tuning, after which the strings give
/// way anyway.
///
/// If the piano is far away from the concert pitch, all keys are marked as
/// being off by the offset that was measured with A4. This is an assumption,
/// but it allows to estimate the overpull right from the start. Each marker is
/// replaced by the measured value as soon as the key is tuned.
/// \return false if the keyboard is too small for the computation
///////////////////////////////////////////////////////////////////////////////

bool PianoManager::setTypicalTuningCurve ()
{
    const int K = mPiano.getKeyboard().getNumberOfKeys();
    auto inharmonicity = [this] (int k)
    { return mPiano.getExpectedInharmonicity(mPiano.getEqualTempFrequency(k,0,440)); };
    const std::vector<double> pitch = stretchcurve::compute
            (K, mPiano.getKeyboard().getKeyNumberOfA4(), inharmonicity);
    if (pitch.empty()) return false;

    for (int k=0; k<K; ++k)
    {
        // Computed frequencies always refer to A4 = 440 Hz
        const double f = mPiano.getDefiningTempFrequency(k, pitch[k], 440);
        Key &key = mPiano.getKey(k);
        key.setComputedFrequency(f);
        key.setTunedFrequency(mPiano.hasPitchOffset() ? f*mPiano.getActualPitch()/440.0 : 0);
        key.setOverpull(0);
        MessageHandler::send<MessageKeyDataChanged>(k, mPiano.getKeyPtr(k));
    }
    return true;
}


//-----------------------------------------------------------------------------
//			            Message listener and dispatcher
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Message listener and dispatcher.
/// \param m : Pointer to the message.
///////////////////////////////////////////////////////////////////////////////

void PianoManager::handleMessage(MessagePtr m)
{
    EptAssert(m, "Message has to exist!");

    switch (m->getType())
    {
    case Message::MSG_PROJECT_FILE:
    {
        auto message(std::static_pointer_cast<MessageProjectFile>(m));
        switch (message->getFileMessageType())
        {
        case MessageProjectFile::FILE_CREATED:
        case MessageProjectFile::FILE_OPENED:
            // on open or create (new file) we select the next nex
            MessageHandler::sendUnique<MessageKeySelectionChanged>(findNextKey(-1), nullptr);
            break;
        default:
            break;
        }
        break;
    }
    case Message::MSG_MODE_CHANGED:
    {
        auto message(std::static_pointer_cast<MessageModeChanged>(m));
        mOperationMode = message->getMode();
        if (mOperationMode==MODE_RECORDING)
        {
            int nextkey = findNextKey(-1);
            MessageHandler::send<MessageKeySelectionChanged>(nextkey, mPiano.getKeyPtr(nextkey));
        }
    }
    break;
    case Message::MSG_PITCH_MEASUREMENT:
    {
        // Select A4. This is done here because on entering the recording mode
        // the next unrecorded key is selected, see above.
        auto message(std::static_pointer_cast<MessagePitchMeasurement>(m));
        if (message->getStatus() == MessagePitchMeasurement::Status::REQUESTED)
        {
            const int keyA4 = mPiano.getKeyboard().getKeyNumberOfA4();
            MessageHandler::send<MessageKeySelectionChanged>(keyA4, mPiano.getKeyPtr(keyA4), piano::STATE_FORCED);
        }
    }
    break;
    case Message::MSG_KEY_SELECTION_CHANGED:
    {
        auto message(std::static_pointer_cast<MessageKeySelectionChanged>(m));
        mSelectedKey = message->getKeyNumber();
        mForcedRecording = message->isForced();
    }
    break;
    case Message::MSG_FINAL_KEY:
    {
        auto message(std::static_pointer_cast<MessageFinalKey>(m));
        auto keyptr = message->getFinalKey(); // get shared pointer to the new key
        int keynumber = message->getKeyNumber();
        EptAssert(keynumber >= 0 && keynumber < mPiano.getKeyboard().getNumberOfKeys(),"Range of keynumber");
        handleNewKey(keynumber,keyptr);
    }
    break;
    case Message::MSG_CHANGE_TUNING_CURVE:
    {
        auto message(std::static_pointer_cast<MessageChangeTuningCurve>(m));
        int keynumber = message->getKeyNumber();
        double frequency = message->getFrequency();
        EptAssert(keynumber >= 0 and keynumber < mPiano.getKeyboard().getNumberOfKeys(), "range of keynumber");
        mPiano.getKey(keynumber).setComputedFrequency(frequency);
        MessageHandler::send<MessageKeyDataChanged>(keynumber, mPiano.getKeyPtr(keynumber));
    }
    break;
    default:
    break;
    }
}

//-----------------------------------------------------------------------------
//              Take action of a new key has been identified
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Handle the event that a key has been successfully indentified.
///
/// This function decides whether to accept or reject a keystroke identified
/// by the FFTAnalyzer and then sets the key in the mPiano.
/// \param keynumber : Number of the key that was recognized.
/// \param keyptr : Shared pointer to the key object.
///////////////////////////////////////////////////////////////////////////////

void PianoManager::handleNewKey (int keynumber, std::shared_ptr<Key> keyptr)
{
    if (mOperationMode == MODE_RECORDING)
    {
        if (keynumber==mSelectedKey or mForcedRecording)
        {
            std::cout << "PianoManager: Sucessfully inserted new key spectrum" << std::endl;
            mPiano.setKey(mSelectedKey,*keyptr);
            // notify, that key data changed (e.g. tuning curve will redraw)
            MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, mPiano.getKeyPtr(mSelectedKey));

#if CONFIG_ENABLE_XMGRACE
            std::ofstream os ("4-quality.dat");
            for (auto &p : mPiano.getKeyboard().getKeys())
                os << p.getRecognitionQuality() << std::endl;
            os.close();
#endif
        }
    }
    else if (mOperationMode == MODE_TUNING)
    {
        double frequency = keyptr->getTunedFrequency();
        double overpull  = keyptr->getOverpull();
        double tuned  = keyptr->getTunedFrequency();
        Key* keypointer = mPiano.getKeyPtr(keynumber);
        if (keynumber==mSelectedKey or mForcedRecording)
            keypointer->setTunedFrequency(frequency);
        keypointer->setOverpull(overpull);
        keypointer->setTunedFrequency(tuned);
        MessageHandler::send<MessageKeyDataChanged>(keynumber, keypointer);

    }
}


//-----------------------------------------------------------------------------
//                             Find next key
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the next key to be recorded.
///
/// Once a key has been recorded successfully, this function determines who
/// ist next.
/// \param keynumber : Number of the current key.
/// \return Number of the next key to be recorded.
///////////////////////////////////////////////////////////////////////////////

int PianoManager::findNextKey (int keynumber) // -1 if none
{
    const int K = mPiano.getKeyboard().getNumberOfKeys();
    if (keynumber < K-1)
    {
        if (mPiano.getKey(keynumber+1).isRecorded() == false) return keynumber+1;
    }
    // Search for incomplete key from the left
    for (int k=0; k<K; ++k) {
        if (mPiano.getKey(k).isRecorded() == false) {
            return k;
        }
    }
    return -1;
}
