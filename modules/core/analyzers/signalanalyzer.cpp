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
//                               Signal analyzer
//=============================================================================

#include "signalanalyzer.h"
#include "recordingrating.h"

#include "../system/log.h"
#include "../system/timer.h"
#include "../config.h"
#include "../settings.h"
#include "../messages/messagehandler.h"
#include "../messages/messageprojectfile.h"
#include "../messages/messagenewfftcalculated.h"
#include "../messages/messagefinalkey.h"
#include "../messages/messagemodechanged.h"
#include "../messages/messagepreliminarykey.h"
#include "../messages/messagekeyselectionchanged.h"
#include "../messages/messagetuningdeviation.h"
#include "../messages/messagesignalanalysis.h"
#include "../messages/messagepitchmeasurement.h"
#include "../audio/recorder/audiorecorder.h"
#include "../math/mathtools.h"

#include <cmath>
#include <iostream>
#include <map>
#include <algorithm>
#include <numeric>

// Pianos fade away slowly, whereas most noises are over after a fraction of a
// second. The beginning of the sound is therefore sufficient.
const double SignalAnalyzer::TONALITY_DURATION = 0.6;

// Determined with recorded piano tones and noises (coughing, knocking, ...).
// The knock of the hammer is louder than the tone in the highest octave.
const double SignalAnalyzer::MINIMAL_TONALITY = 0.7;
const double SignalAnalyzer::MINIMAL_TONALITY_TREBLE = 0.3;

// Determined in the same way for the tuning mode. The strongest line of a piano
// tone was usually found 30 dB or more above its surroundings.
const double SignalAnalyzer::MINIMAL_PROMINENCE = 25;

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor of the SignalAnalyzer
/// \param recorder : pointer to the implementation of the AudioRecorder
///////////////////////////////////////////////////////////////////////////////

SignalAnalyzer::SignalAnalyzer(AudioRecorder *recorder) :
    mPiano(nullptr),
    mDataBuffer(),
    mAudioRecorder(recorder),
    mRecording(false),
    mKeyRecognizer(this),
    mSelectedKey(-1),
    mStartKey(-1),
    mKeyForced(false),
    mAnalyzerRole(ROLE_IDLE),
    mPitchMeasurement(false),
    mRoughFrequency(0)
{}


//-----------------------------------------------------------------------------
//                        Initialization procedure
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Initializes the SignalAnalyzer and its components
///
/// This function will initialize the KeyRecognizer that could take a while if
/// the fft transform shall be optimized.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::init()
{
#if CONFIG_OPTIMIZE_FFT
    mKeyRecognizer.init(true);
#else
    mKeyRecognizer.init(false);
#endif
    mKeyCountStatistics.clear();
}


//-----------------------------------------------------------------------------
//                          Stop the signal analyzer
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Stop the signal analyzer
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::stop()
{
    mKeyRecognizer.stop();
    SimpleThreadHandler::stop();
}

//-----------------------------------------------------------------------------
//			            Message receiver and dispatcher
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Message receiver and dispatcer
/// \param m : pointer to the received message
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::handleMessage(MessagePtr m)
{
    switch (m->getType())
    {
    case Message::MSG_PROJECT_FILE:
    {
        // stop the thread
        this->stop();
        auto mpf(std::static_pointer_cast<MessageProjectFile>(m));
        mPiano = &mpf->getPiano();
        // new piano or new pitch: forget the old measurements
        if (mpf->getFileMessageType() != MessageProjectFile::FILE_SAVED) clearRecordedPitches();
        updateOverpull();
        break;
    }
    case Message::MSG_RECORDING_STARTED:    // start thread
        start();
        break;
    case Message::MSG_RECORDING_ENDED:
        mRecording = false;            // set a flag to terminate thread
        break;
    case Message::MSG_KEY_SELECTION_CHANGED:
    {
        auto mfkr(std::static_pointer_cast<MessageKeySelectionChanged>(m));
        mSelectedKey = mfkr->getKeyNumber();
        mKeyForced = mfkr->isForced();
        mRoughFrequency = 0;    // belongs to the previous key
        // The automatic selection moves by one key only, otherwise it was the user
        if (mKeyForced or std::abs(mSelectedKey-mStartKey) > 1) mStartKey = mSelectedKey;
        // Changing the size clears the buffer. While recording, the size does not
        // depend on the key and the beginning of the sound must not get lost.
        if (mAnalyzerRole != ROLE_RECORD_KEYSTROKE) updateDataBufferSize();
        break;
    }
    case Message::MSG_PITCH_MEASUREMENT:
    {
        auto mpm(std::static_pointer_cast<MessagePitchMeasurement>(m));
        if (mpm->getStatus() == MessagePitchMeasurement::Status::REQUESTED) mPitchMeasurement = true;
        else if (mpm->getStatus() == MessagePitchMeasurement::Status::CANCELED) mPitchMeasurement = false;
        break;
    }
    case Message::MSG_CLEAR_RECORDING:
        clearRecordedPitches();
        break;
    case Message::MSG_MODE_CHANGED:
    {
        auto mmc(std::static_pointer_cast<MessageModeChanged>(m));
        switch (mmc->getMode())
        {
        case MODE_RECORDING:
            changeRole(ROLE_RECORD_KEYSTROKE);
            break;
        case MODE_TUNING:
            changeRole(ROLE_ROLLING_FFT);
            updateOverpull();
            break;
        default:
            changeRole(ROLE_IDLE);
            break;
        }

        break;
    }
    default:
        break;
    }
}


//-----------------------------------------------------------------------------
//			            Function to handle role changing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Changes the current role of the signal analyzer
///
/// This will stop all current actions first, and then adjust all parameters.
///
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::changeRole(AnalyzerRole role)
{
    stop();
    mAnalyzerRole = role;
    updateDataBufferSize();
}


//-----------------------------------------------------------------------------
//                         Update data buffer size
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Update data buffer size
///
/// In the EPT the signal analyzer can be in different modes. In the recording
/// mode the signal is incrementally analyzed while in the tuning mode short
/// chunks are analyzed (rolling fft) in order to ensure a quick reaction of the
/// tuning indicator. Depending on that mode, different buffer sizes are
/// needed. This function adjusts the actual buffer size.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::updateDataBufferSize()
{
    std::lock_guard<std::mutex> lock(mDataBufferMutex);

    switch (mAnalyzerRole.load())
    {
        case ROLE_IDLE:
            break;
        case ROLE_RECORD_KEYSTROKE:
        {
            // Initialize the local circular buffer which holds about a minute of data
            mDataBuffer.resize(mAudioRecorder->getSampleRate() *
                               AUDIO_BUFFER_SIZE_IN_SECONDS);
            break;
        }
        case ROLE_ROLLING_FFT:
        {
            // Initialize the local circular buffer which holds 0.5...3 seconds of data
            const int globalKey = mSelectedKey + 48 - mPiano->getKeyboard().getKeyNumberOfA4();
            const double timeAtHighest = 0.5;
            const double timeAtLowest = 3;
            const double time = (timeAtHighest - timeAtLowest) * globalKey / 88 + timeAtLowest;
            mDataBuffer.resize(static_cast<size_t>(mAudioRecorder->getSampleRate() * time));
            break;
        }
    }
    mDataBuffer.clear();
}


//-----------------------------------------------------------------------------
//                      Signal analyzer thread function
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Thread function of the SignalAnalyzer
///
/// This is the main function of the SignalAnalyzer which is running in an
/// independent thread. It is started by a message from the AudioRecorder when
/// the recording begins. By calling the AudioRecorder via the readAll function
/// the actual data is read and processed.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::workerFunction()
{
    setThreadName("SignalAnalyzer");
    // record the signal
    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE or mAnalyzerRole == ROLE_ROLLING_FFT)
    {
        mAnalysisResult = MessageSignalAnalysis::Result::SUCCESSFULL;
        mDetectedKey = mExpectedKey = -1;

        recordSignal();

        // Send message
        MessageHandler::send<MessageSignalAnalysis>(MessageSignalAnalysis::Status::STARTED);

        // stop the KeyRecognizer
        mKeyRecognizer.stop();

        // post process after recording
        recordPostprocessing();

        // Send message
        MessageHandler::send<MessageSignalAnalysis>(
                    MessageSignalAnalysis::Status::ENDED, mAnalysisResult,
                    mInvalidRecoringCounter, mDetectedKey, mExpectedKey);
    }
}


//-----------------------------------------------------------------------------
//                               Record signal
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Record signal and perform FFT's in regular intervals
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::recordSignal()
{
    if (cancelThread()) {return;}

    mRecording = true;

    mDataBufferMutex.lock();
    mDataBuffer.clear();
    mDataBufferMutex.unlock();

    // Reset the statistics for the majority of recognized keys
    mKeyCountStatistics.clear();
    mStartKey = mSelectedKey;

    // Create a shared pointer to a vector containing the powerspectrum
    mPowerspectrum = std::make_shared<FFTData>();
    EptAssert(mPowerspectrum, "powerspectrum is accessed after while loop, be sure it is a valid pointer initially");

    // Define a timer in order to send only a limited rate of FFTs.
    Timer timer;

    // define the packed to store audio data
    AudioRecorder::PacketType packet;

    // read all data from the audio recorder to clear all buffered data
    mAudioRecorder->readAll(packet);

    // get the sampling rate
    uint samplingrate = mAudioRecorder->getSampleRate();

    // Loop that continuously reads the audio stream and performs FFTs
    while (mRecording and not cancelThread())
    {
        timer.reset();
        mAudioRecorder->readAll(packet);    // Read audio data
        if (packet.size() > 0)
        {
            // lock the data puffer if new data available during compile comutation run
            std::lock_guard<std::mutex> lock(mDataBufferMutex);

            for (auto &d : packet) mDataBuffer.push_back(d);

            if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE) {
                if (mDataBuffer.size() == mDataBuffer.maximum_size()) {
                    LogW("Audio buffer size in SignalAnalyzer reached.");
                }
            }

            // If the buffer has accumulated a certain minimum of data
            if (mDataBuffer.size() > (samplingrate * MINIMAL_FFT_INTERVAL_IN_MILLISECONDS) / 1000)
            {

                // Get audio data and make it suitable for analysis
                mProprocessedSignal = mDataBuffer.getOrderedData();

                // check if there is data in the buffer
                bool dataInBuffer = false;
                for (auto &d : mProprocessedSignal) {
                    if (d * d > 0) {
                        // this element contains data
                        dataInBuffer = true;
                        break;
                    }
                }
                if (!dataInBuffer) {// no data in buffer
                    continue;
                }

                // preprocess signal
                signalPreprocessing(mProprocessedSignal);
                CHECK_CANCEL_THREAD;

                // process signal
                signalProcessing(mProprocessedSignal, samplingrate);

                // Finally let's wait until a certain minimal time has elapsed.
                timer.waitUntil (MINIMAL_FFT_INTERVAL_IN_MILLISECONDS);
            }
        }
        timer.wait(50);
    }
    LogI("Recording complete, total FFT size = %d.",static_cast<int>(mPowerspectrum->fft.size()));
}


//-----------------------------------------------------------------------------
//                           Analyze final signal
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Analyze the final signal (in recording mode only)
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::analyzeSignal()
{
    CHECK_CANCEL_THREAD;

    // The user has muted the microphone while recording: forget the sound
    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE and mAudioRecorder->isDiscarded())
    {
        LogI("Recording was aborted by the user. Cancel analysis.");
        mAnalysisResult = MessageSignalAnalysis::Result::DISCARDED;
        return;
    }

    // The recording may be intended to measure the pitch only
    if (mPitchMeasurement and mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        measurePitch();
        return;
    }

    // While tuning, this function is called repeatedly. The last result counts.
    mAnalysisResult = MessageSignalAnalysis::Result::SUCCESSFULL;

    //  and determine key from the key statistics
    int keynumber = identifySelectedKey();
    LogI("Detected key: %d", keynumber);

    // check the audio signal for possible
    // clipping effects and unusually long strings of zero amplitudes
    detectClipping(mDataBuffer.getOrderedData());

    CHECK_CANCEL_THREAD;

    // if the key is forced, we use the forced key number
    if (mKeyForced) {keynumber = mSelectedKey;}

    // remember the keys in order to inform the user
    const int selectedKey = mSelectedKey;
    mDetectedKey = keynumber;
    mExpectedKey = selectedKey;

    // Coughing or a knock at the piano must not replace a key
    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        if (not isTone(keynumber))
        {
            mAnalysisResult = MessageSignalAnalysis::Result::NO_TONE;
            return;
        }
    }

    // check if a correct key was found
    if (keynumber < 0)
    {
        LogI("Final key could not be found. Cancel analysis.");
        if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE) mAnalysisResult = MessageSignalAnalysis::Result::NOT_RECOGNIZED;
        return;
    }

    // check if found key equates the keynumber
    if (keynumber != selectedKey)
    {
        ++mInvalidRecoringCounter;
        mAnalysisResult = MessageSignalAnalysis::Result::INVALID;
        LogW("Final detected key does not match the selected key. %d invalid recordings. Cancel analysis.", mInvalidRecoringCounter);
        return;
    }

    mInvalidRecoringCounter = 0;

    // If the key was successfully identified start call the FFTAnalyzer
    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        // returns a pair consisting of error code and key-shared-ptr
        // The peak is searched within +/-40 cents. If the string is farther away
        // from its nominal frequency, the search starts where it was found.
        double pitch = getExpectedPitch(keynumber);
        const int keyNumberOfA4 = mPiano->getKeyboard().getKeyNumberOfA4();
        const double rough = mRoughFrequency;
        // forced keys are searched at the fundamental, which is too weak in the bass
        if (rough > 0 and not mPiano->hasPitchOffset() and
            (not mKeyForced or keynumber >= keyNumberOfA4-24))
        {
            const double found = rough / FFTAnalyzer::estimateFrequency(keynumber, 1.0, keyNumberOfA4);
            const double cents = fabs(1200*log2(found/pitch));
            if (cents > 25 and cents < 200) pitch = found;
        }
        auto result = mFFTAnalyser.analyse(mPiano, mPowerspectrum, keynumber, pitch);

        if (result.first != FFTAnalyzerErrorTypes::ERR_NONE) // if error
        {
            mAnalysisResult = MessageSignalAnalysis::Result::NOT_RECOGNIZED;
            MessageHandler::send<MessageNewFFTCalculated>(result.first);
        }
        else if (RecordingRating(*result.second).getLevel() == RecordingRating::Level::POOR)
        {
            // Hardly any partial stands out from the noise, for example if somebody
            // was talking. The frequency would be arbitrary and must not replace a key.
            LogI("No clear partials found. Cancel analysis.");
            mAnalysisResult = MessageSignalAnalysis::Result::NO_TONE;
        }
        else
        {
            // remember how much this key is out of tune
            if (mPiano->hasPitchOffset())
            {
                std::lock_guard<std::mutex> lock(mRecordedPitchesMutex);
                mRecordedPitches[keynumber] = result.second->getRecordedFrequency() /
                        FFTAnalyzer::estimateFrequency(keynumber, 1.0, keyNumberOfA4);
            }

            // send the result
            MessageHandler::send<MessageFinalKey>(keynumber, result.second);
            MessageHandler::send<MessagePreliminaryKey>(-1,0);
        }
    }
    else if (mAnalyzerRole == ROLE_ROLLING_FFT)
    {
        std::shared_ptr<Key> key = std::make_shared<Key>(mPiano->getKey(keynumber));
        // If the pitch is changed, the string may be far away from its target
        const double roughFrequency = mPiano->hasPitchOffset() ? mRoughFrequency.load() : 0;
        FrequencyDetectionResult result = mFFTAnalyser.detectFrequencyOfKnownKey(
                    mPowerspectrum, mPiano, *key, keynumber, roughFrequency);

        // The method above always finds a maximum, even if there is only noise. If
        // there is no string at this frequency, nothing is sent. The indicator then
        // keeps the last valid value and the key is not marked as tuned.
        if (result->error == FFTAnalyzerErrorTypes::ERR_NONE and
            computeProminence(result->detectedFrequency, 25) < MINIMAL_PROMINENCE) return;

        if (result->error != FFTAnalyzerErrorTypes::ERR_NONE) // if error
            MessageHandler::send<MessageNewFFTCalculated>(result->error);
        else
        {
            key->setTunedFrequency(result->detectedFrequency);
            MessageHandler::send<MessageFinalKey>(keynumber, key);
        }
        result->overpullInCents = key->getOverpull();
        MessageHandler::send<MessageTuningDeviation>(result);
    }
}

//-----------------------------------------------------------------------------
//             Pianos that are far away from the concert pitch
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Measure the pitch of A4 in the final signal
///
/// Used if the piano may be far out of tune. The sound alone does not tell
/// which key was hit, since an A4 that is a semitone flat sounds like a G#4.
/// The user is therefore asked to strike A4. The frequency is first estimated
/// without any assumption about the pitch, then it is determined accurately
/// in the vicinity of the estimate. The result is sent by a message, the key
/// itself is not stored.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::measurePitch()
{
    const double maxOffset = 400;   // plausible distance from the concert pitch in cents

    double frequency = 0;
    if (mPowerspectrum and mPowerspectrum->isValid())
    {
        const double estimate = mKeyRecognizer.estimateFrequency(mPiano, mPowerspectrum);
        if (estimate>0 and fabs(1200*log2(estimate/mPiano->getConcertPitch())) < maxOffset)
        {
            auto result = mFFTAnalyser.analyse(mPiano, mPowerspectrum,
                                               mPiano->getKeyboard().getKeyNumberOfA4(), estimate);
            if (result.first == FFTAnalyzerErrorTypes::ERR_NONE)
                frequency = result.second->getRecordedFrequency();
        }
        LogI("Pitch measurement: estimate %f Hz, result %f Hz", estimate, frequency);
    }

    if (frequency > 0)
    {
        mPitchMeasurement = false;
        MessageHandler::send<MessagePitchMeasurement>(MessagePitchMeasurement::Status::FINISHED, frequency);
    }
    // otherwise wait for the next keystroke
    else MessageHandler::send<MessagePitchMeasurement>(MessagePitchMeasurement::Status::FAILED);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Pitch that is expected for a certain key while recording
///
/// Old pianos are often out of tune unevenly, for example the treble more
/// than the bass. The pitch measured with A4 is therefore only the starting
/// point. As soon as three keys have been recorded, the median of the (up to
/// five) nearest ones is used. The median is not affected by a single wrong
/// recording.
/// \param keynumber : Number of the key, -1 if unknown
/// \return Frequency of A4 in Hz to which the key refers. If the piano is not
/// far out of tune, this is the concert pitch.
///////////////////////////////////////////////////////////////////////////////

double SignalAnalyzer::getExpectedPitch (int keynumber)
{
    if (not mPiano->hasPitchOffset() or keynumber < 0) return mPiano->getActualPitch();

    // sort the other recorded keys by their distance
    std::vector<std::pair<int,double>> neighbors;
    {
        std::lock_guard<std::mutex> lock(mRecordedPitchesMutex);
        for (auto &p : mRecordedPitches) if (p.first != keynumber)
            neighbors.push_back({std::abs(p.first-keynumber), p.second});
    }
    if (neighbors.size() < 3) return mPiano->getActualPitch();
    std::sort(neighbors.begin(), neighbors.end());
    if (neighbors.size() > 5) neighbors.resize(5);

    std::vector<double> pitches;
    for (auto &n : neighbors) pitches.push_back(n.second);
    std::sort(pitches.begin(), pitches.end());
    return pitches[pitches.size()/2];
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Forget how much the recorded keys were out of tune
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::clearRecordedPitches()
{
    std::lock_guard<std::mutex> lock(mRecordedPitchesMutex);
    mRecordedPitches.clear();
}


//-----------------------------------------------------------------------------
//                  Pianos where only a part is out of tune
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Pitch in the vicinity of a key according to the recorded keys
///
/// Often only a part of the piano is out of tune, for example the treble is
/// flat while A4 is all right. The nearest recorded key tells where a string
/// can be expected, provided that the three nearest ones agree. Keys that have
/// been tuned after the recording are ignored because their strings are no
/// longer there.
/// \param keynumber : Number of the key
/// \return Frequency of A4 in Hz to which the key refers
///////////////////////////////////////////////////////////////////////////////

double SignalAnalyzer::getLocalPitch (int keynumber)
{
    const double pitch = getExpectedPitch(keynumber);
    const Keyboard &keyboard = mPiano->getKeyboard();
    std::vector<double> pitches;
    for (int distance=1; distance<=6 and pitches.size()<3; ++distance)
        for (int k : {keynumber-distance, keynumber+distance})
        {
            if (k<0 or k>=keyboard.getNumberOfKeys()) continue;
            const Key &key = mPiano->getKey(k);
            if (not key.isRecorded() or key.getTunedFrequency() > 0) continue;
            pitches.push_back(key.getRecordedFrequency() /
                              FFTAnalyzer::estimateFrequency(k, 1.0, keyboard.getKeyNumberOfA4()));
        }
    if (pitches.size() < 3) return pitch;
    // If the neighbors do not agree, they tell nothing about this key
    const auto range = std::minmax_element(pitches.begin(), pitches.end());
    if (1200*log2(*range.second / *range.first) > 60) return pitch;
    return pitches.front();
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compare the sound with the keys that have already been recorded
///
/// If a string is flat by more than half a semitone, its frequency is closer
/// to the nominal frequency of the key below. Then the program would replace
/// that key although it is already recorded. However, a recorded string sounds
/// always the same. If the frequency differs from it, another key was struck.
/// Therefore the key selected at the beginning and its neighbors are compared with the sound:
/// Recorded keys have to fit well, for the others a large tolerance is allowed.
/// If nothing fits, the key found by the KeyRecognizer is used. This is the
/// case if a string has been tuned and is recorded again.
/// \param keynumber : Number of the key found by the KeyRecognizer
/// \param frequency : Frequency found by the KeyRecognizer in Hz
/// \return Number of the key
///////////////////////////////////////////////////////////////////////////////

int SignalAnalyzer::assignKey (int keynumber, double frequency)
{
    if (keynumber<0 or frequency<=0 or mStartKey<0 or mKeyForced) return keynumber;

    const double toleranceRecorded = 12;    // in cents
    const double toleranceOther = 35;
    double smallest = 2.5;                  // maximal distance in units of the tolerance
    int result = keynumber;
    const Keyboard &keyboard = mPiano->getKeyboard();
    for (int k=mStartKey-1; k<=mStartKey+1; ++k)
    {
        if (k<0 or k>=keyboard.getNumberOfKeys()) continue;
        const Key &key = mPiano->getKey(k);
        const bool recorded = (key.isRecorded() and key.getRecordedFrequency() > 0
                               and key.getTunedFrequency() <= 0);
        const double expected = recorded ? key.getRecordedFrequency() :
            FFTAnalyzer::estimateFrequency(k, getLocalPitch(k), keyboard.getKeyNumberOfA4());
        const double distance = fabs(1200*log2(frequency/expected)) /
                                (recorded ? toleranceRecorded : toleranceOther);
        if (distance < smallest)
        {
            smallest = distance;
            result = k;
        }
    }
    return result;
}


//-----------------------------------------------------------------------------
//                     Distinguish piano tones from noise
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute how much a sound resembles a tone
///
/// The spectrum of a string consists of a few sharp lines. Coughing, clearing
/// one's throat or a knock have a broad spectrum. This function computes which
/// part of the energy is found in the 12 strongest lines at the beginning of
/// the sound.
/// \return Number between 0 (noise) and 1 (tone)
///////////////////////////////////////////////////////////////////////////////

double SignalAnalyzer::computeTonality ()
{
    const double sr = mAudioRecorder->getSampleRate();
    // No lock: recordSignal() already holds mDataBufferMutex when it calls this
    // function, and nobody else changes the buffer during the final analysis.
    FFTWVector signal = mDataBuffer.getOrderedData();
    mAudioRecorder->cutSilence(signal);
    // Skip the knock of the hammer
    const size_t knock = static_cast<size_t>(sr/20);
    if (signal.size() <= 2*knock) return 0;
    signal.erase(signal.begin(), signal.begin()+knock);
    const size_t N = static_cast<size_t>(sr*TONALITY_DURATION);
    if (signal.size() > N) signal.resize(N);

    // Remove the mean value and apply a Hann window
    const size_t size = signal.size();
    const double mean = std::accumulate(signal.begin(), signal.end(), 0.0) / size;
    for (size_t i=0; i<size; ++i)
        signal[i] = (signal[i]-mean) * 0.5 * (1-cos(MathTools::TWO_PI*i/(size-1)));

    FFTWVector power;
    PerformFFT(signal, power);

    // Range of frequencies without rumble and hiss
    const int q1 = MathTools::roundToInteger(50*size/sr);
    const int q2 = std::min(static_cast<int>(power.size()), MathTools::roundToInteger(6000*size/sr));
    if (q1 >= q2) return 0;
    const double total = std::accumulate(power.begin()+q1, power.begin()+q2, 0.0);
    if (total <= 0) return 0;

    double sum = 0;
    const int lines = 12, width = 3;        // width of a line: +/- 3 bins
    for (int line=0; line<lines; ++line)
    {
        const int peak = static_cast<int>(std::max_element(power.begin()+q1, power.begin()+q2) - power.begin());
        for (int q=std::max(q1,peak-width); q<=std::min(q2-1,peak+width); ++q)
        {
            sum += power[q];
            power[q] = 0;
        }
    }
    return sum/total;
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Decide whether the recorded sound is a tone or a noise
/// \param keynumber : Number of the recognized key, -1 if unknown
/// \return true if the sound may be a piano tone
///////////////////////////////////////////////////////////////////////////////

bool SignalAnalyzer::isTone (int keynumber)
{
    const double tonality = computeTonality();
    // The limit decreases from A5 to A6 (12 and 24 keys above A4)
    const int distance = (keynumber < 0 ? 0 : keynumber - mPiano->getKeyboard().getKeyNumberOfA4());
    const double weight = MathTools::restrictToInterval((distance-12)/12.0, 0, 1);
    const double limit = (1-weight)*MINIMAL_TONALITY + weight*MINIMAL_TONALITY_TREBLE;
    LogI("Tonality: %f, limit: %f", tonality, limit);
    return tonality >= limit;
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute how clearly a string stands out from its surroundings
///
/// Used in the tuning mode, where the indicator has to react quickly and where
/// the frequency of the string is already known. A string produces sharp lines
/// at its partials, whereas the spectrum of a noise is broad. For each of the
/// first partials the strongest line near the expected position is compared with
/// the typical level (median) half way down and up to the neighboring partials.
/// The best partial counts, because the fundamental may be missing in the bass
/// and the higher partials in the treble.
/// \param frequency : Fundamental frequency in Hz where the string is expected
/// \param cents : Tolerance of the position in cents
/// \return Distance in dB. If the sound is still too short to tell the partials
/// apart, the result is 0.
///////////////////////////////////////////////////////////////////////////////

double SignalAnalyzer::computeProminence (double frequency, double cents)
{
    // No lock: recordSignal() already holds mDataBufferMutex (see computeTonality)
    FFTWVector signal = mDataBuffer.getOrderedData();
    const size_t size = signal.size();
    if (size < 2 or frequency <= 0) return 0;

    // Remove the mean value and apply a Hann window. Without the window even a
    // pure tone would be smeared out over the whole spectrum.
    const double mean = std::accumulate(signal.begin(), signal.end(), 0.0) / size;
    for (size_t i=0; i<size; ++i)
        signal[i] = (signal[i]-mean) * 0.5 * (1-cos(MathTools::TWO_PI*i/(size-1)));
    FFTWVector power;
    PerformFFT(signal, power);

    const int partials = 8;             // number of partials to be checked
    const double maximalFrequency = 10000;
    const double binsPerHz = static_cast<double>(size) / mAudioRecorder->getSampleRate();
    const double tolerance = pow(2.0, cents/1200) - 1;
    const double B = mPiano->getExpectedInharmonicity(frequency);
    const int last = static_cast<int>(power.size()) - 1;

    double result = 0;
    for (int n=1; n<=partials; ++n)
    {
        const double f = frequency * n * sqrt((1+B*n*n)/(1+B));
        if (f > maximalFrequency) break;
        const double center = f * binsPerHz;
        const double width = std::max(2.0, center*tolerance);
        const double range = std::max(0.45*frequency*binsPerHz, width+3);
        const int q1 = std::max(1, static_cast<int>(center-range));
        const int q2 = std::min(last, static_cast<int>(center+range));
        if (q2-q1 < 8) break;           // sound too short or frequency too high
        const int p1 = std::max(q1, static_cast<int>(ceil(center-width)));
        const int p2 = std::min(q2, static_cast<int>(floor(center+width)));
        if (p1 > p2) break;
        const double peak = *std::max_element(power.begin()+p1, power.begin()+p2+1);

        std::vector<double> surroundings(power.begin()+q1, power.begin()+q2+1);
        const auto middle = surroundings.begin() + surroundings.size()/2;
        std::nth_element(surroundings.begin(), middle, surroundings.end());
        if (peak > 0 and *middle > 0)
            result = std::max(result, 10*log10(peak / *middle));
    }
    return result;
}


//-----------------------------------------------------------------------------
//               process the signal after recording has finished
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Process the singal after recording has finsihed
///
/// In the ROLE_RECORD_KEYSTROKE this will perform the actual analysis of the
/// complete recorded signal while in the ROLE_ROLLING_FFT this wont do anything.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::recordPostprocessing()
{
    CHECK_CANCEL_THREAD;

    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        // do the actual fft analysis
        analyzeSignal();
        // Debug output for signals
#if CONFIG_ENABLE_XMGRACE
        std::cout << "SignalAnalyzer: Writing xmgrace files" << std::endl;

        // this is only for development and will be removed
        // do the actual fft analysis
        MessageHandler::send(Message::MSG_SIGNAL_ANALYSIS_STARTED);
        WriteSignal("1-preprocessed-signal.dat", mProprocessedSignal);
        WriteSignal("0-raw-signal.dat", mDataBuffer.getOrderedData());
        WriteFFT   ("2-final-fft.dat",mPowerspectrum.get()->fft);
#endif  // CONFIG_ENABLE_XMGRACE

        // sleep a bit to wait for the synthesizer to finish and to display the quality
        msleep(1500);
    }
    else if (mAnalyzerRole == ROLE_ROLLING_FFT) updateOverpull();
}


//-----------------------------------------------------------------------------
//                            Update overpulls
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Update overpulls
///
/// This function calls the overpull module to compute a new overpull value.
/// If the new value is different from the old one the new value is stored
/// and a message is sent to the GUI to update the corresponding marker.
///
/// The red marker of a key is moved by the change of its overpull because the
/// string gives way when other strings are tightened. The class Key limits the
/// overpull to 25 cents. The change must not be computed from the limited value:
/// otherwise the marker would rise with each measurement, although nobody has
/// touched the string. Therefore, the unlimited values are stored here.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::updateOverpull ()
{
    int K = mPiano->getKeyboard().getNumberOfKeys();
    if (static_cast<int>(mUnlimitedOverpull.size()) != K) mUnlimitedOverpull.assign(K,0);
    for (int keynumber=0; keynumber<K; ++keynumber)
    {
        // Compute the new overpull value depending on the current tune
        double overpull = mOverpull.getOverpull(keynumber,mPiano);

        // Get the currently displayed overpull value and compute the change
        double currentoverpull = mPiano->getKey(keynumber).getOverpull();
        const double limit = 25;    // see Key::setOverpull
        const double previous = (fabs(currentoverpull) >= limit)
                ? mUnlimitedOverpull[keynumber] : currentoverpull;
        double change = overpull-previous;

        // If more change than 1/10 cents then
        if (fabs(change) >= 0.1 or (currentoverpull!=0 and overpull==0))
        {
            // set new overpull value
            mUnlimitedOverpull[keynumber] = overpull;
            std::shared_ptr<Key> key = std::make_shared<Key>(mPiano->getKey(keynumber));
            double existingtune = key->getTunedFrequency();
            if (existingtune>20 and currentoverpull!=0)
                key->setTunedFrequency(existingtune*pow(2,change/1200.0));
            key->setOverpull(overpull); // this informs the tuning curve window
            MessageHandler::send<MessageFinalKey>(keynumber, key);
        }
    }

}

//-----------------------------------------------------------------------------
//			                Signal preprocessing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function for signal preprocessing.
///
/// This function performs several steps to make the input signal ready for the
/// Fourier transformation:</br>
/// 1. Cut subsonic waves
/// 2. Modify the input signal in such a way that the volume is constant.
/// 3. Fade in and out at the end of the buffer
/// \param signal : real-valued vector with PCM data
/// \return Average decay time of the envelope, serving as a rough estimate
/// whether a very low or a very high key has been hit.
///////////////////////////////////////////////////////////////////////////////

double SignalAnalyzer::signalPreprocessing(FFTWVector &signal)
{
    if (signal.size() == 0) {
        LogW("Empty signal. Cancelling the signal preprocessing");
        return 0 ;
    }

    const uint sr = mAudioRecorder->getSampleRate();
    uint N=(uint)signal.size();

    // 1. Remove dc-Bias and cut subsonic waves
    // For a derivation see Mathematica file in the doc folder
    const double dcBias = std::accumulate(signal.begin(), signal.end(), 0.0) / N;
    //for (auto &s : signal) {s -= dcBias;}

    const double f0 = 5;            // Frequency to be suppressed by 50%
    const double a=10.8828*f0/sr;   // Damping factor
    double follow=0;
    for (auto &s : signal)
    {
        // remove dc-bias
        s -= dcBias;

        // subsonic waves
        follow += a*(s-follow);
        s -= follow;
    }

    // cut silence
    mAudioRecorder->cutSilence(signal);

    // signal size may be changed
    N=(uint)signal.size();

    // 2. Determine the initial energy of the keystroke:
    uint blocksize = std::min(N,sr/5);  // 0.2 sec
    if (blocksize<=0) return 0;
    double E0=0;
    for (uint i=0; i<blocksize; i++) E0+=signal[i]*signal[i];
    E0 *= 2.0/blocksize;

    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        // 3. Modify the input signal in such a way that the volume is constant
        const double gamma=50.0/sr;
        double E1=E0,E2=E0,E3=E0;
        for (auto &s : signal) {
            E1 += gamma * (s*s-E1);
            E2 += gamma * (E1-E2);
            E3 += gamma * (E2-E3);
            s /= (sqrt(fabs(E3))+0.001);
        }

        // 4. Fade in and out at the end of the buffer
        blocksize = N/50;
        for (uint i=0; i<blocksize; i++) {
            signal[i]     *= (double)i/blocksize;
            signal[N-i-1] *= (double)i/blocksize;
        }
        return N/log(E0/E3)/sr; // return the average decay time of the envelope
    }
    else if (mAnalyzerRole == ROLE_ROLLING_FFT)
    {
        // 4. Apply a hanning window
        for (size_t n = 0; n < N; ++n) {
//            signal[n] *= 0.5 * (1.0 - cos((MathTools::TWO_PI * n) / (N - 1)));
        }

    }

    return 0;
}

//-----------------------------------------------------------------------------
//			                Signal preprocessing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function for signal processing.
///
/// Create an FFT vector and perform the FFT.
///
/// On ROLE_ROLLING_FFT this will permanentely send FinalFFT
/// On ROLE_RECORD_KEYSTRO this will peramaentely send NewFFT
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::signalProcessing(FFTWVector &signal, int samplingrate) {
    if (signal.size() == 0) {
        LogW("Empty signal. Cancelling the signal processing");
        return;
    } else if (samplingrate <= 0) {
        LogW("Invalid sampling rate. Cancelling the signal processing");
        return;
    }

    mPowerspectrum = std::make_shared<FFTData>();
    mPowerspectrum->samplingRate = samplingrate;
    PerformFFT(signal, mPowerspectrum->fft);
    if (cancelThread()) return;

    // The FFT is too long to be plotted. Therefore, we
    // create here a shorter polygon and transmit it by a message
    std::shared_ptr<FFTPolygon> polygon = std::make_shared<FFTPolygon>();
    createPolygon (mPowerspectrum->fft, *polygon.get());

    MessageHandler::send<MessageNewFFTCalculated>
            ((!mRecording) ? MessageNewFFTCalculated::FFTMessageTypes::FinalFFT :
                       MessageNewFFTCalculated::FFTMessageTypes::NewFFT,
             mPowerspectrum, polygon);

    // recognize key
    // While recording, the strings are where they were found. While tuning, they
    // are anywhere between the pitch found and the concert pitch. Without an
    // offset all these values are equal to the concert pitch.
    const bool tuning = (mAnalyzerRole == ROLE_ROLLING_FFT);
    double pitch = tuning ? mPiano->getActualPitch() : getExpectedPitch(mSelectedKey);
    // A forced key is searched near the pitch of the recorded neighbors
    if (not tuning and mKeyForced and mSelectedKey >= 0) pitch = getLocalPitch(mSelectedKey);
    const double targetPitch = tuning ? mPiano->getConcertPitch() : pitch;
    mKeyRecognizer.recognizeKey(false, mPiano, mPowerspectrum, mSelectedKey, mKeyForced,
                                pitch, targetPitch);

    if (mAnalyzerRole == ROLE_ROLLING_FFT) {
        analyzeSignal();
    }

    // automatic key selection
    if (!Settings::getSingleton().isAutomaticKeySelectionDisabled()) {
        // if the recognizer finds a key next to the current key, change the selected key
        // of course if the user forced the key, this should not work
        // also select the key if there is non selected
        int identifiedKey = identifySelectedKey();
        // While recording, wait until it is clear that the sound is not a noise
        if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE and
            (signal.size() < samplingrate*TONALITY_DURATION or not isTone(identifiedKey)))
            return;
        // While tuning, a noise must not select the neighboring key
        if (tuning and identifiedKey >= 0 and identifiedKey != mSelectedKey and
            computeProminence(FFTAnalyzer::estimateFrequency(identifiedKey,
                    mPiano->getConcertPitch(), mPiano->getKeyboard().getKeyNumberOfA4()),
                    50) < MINIMAL_PROMINENCE)
            return;
        if ((!mKeyForced && abs(identifiedKey - mSelectedKey) == 1 && identifiedKey != -1)
            || mSelectedKey == -1) {
            MessageHandler::sendUnique<MessageKeySelectionChanged>(identifiedKey, mPiano->getKeyPtr(identifiedKey));
        }
    }
}

//-----------------------------------------------------------------------------
//			            Fast Fourier transform
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Perform fast Fourier transform
///
/// This function transforms the real-valued signal of length N to a
/// complex-valued Fourier transform of length N/2+1. Then it computes the
/// power spectrum by computing the intensities (squares).
/// \param signal : reference to the vector of the incoming audio signal.
/// \param powerspectrum : reference to the resulting powerspectrum.
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::PerformFFT (FFTWVector &signal, FFTWVector &powerspectrum)
{
    FFTComplexVector cvec;
    mFFT.calculateFFT(signal,cvec);
    powerspectrum.clear();
    for (auto &c : cvec)
        powerspectrum.push_back (c.real()*c.real()+c.imag()*c.imag());
}


//-----------------------------------------------------------------------------
//			                  Clipping detector
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Clipping detector
///
/// The signature of an overdriven signal is the clipping at certain maximal
/// amplitudes. This is recognized here by counting the PCM values which are
/// close to the maximal amplitude.
///
/// Similarly, some audio devices transmit intermittent data with random
/// strings of zeros in between. This is detected by counting the number of
/// vanishing PCM amplitudes.
/// \param signal : vector holding the incoming audio signal
/// \return true if a problem has been detected, false if not
///////////////////////////////////////////////////////////////////////////////

bool SignalAnalyzer::detectClipping(FFTWVector signal)
{
    int nullcnt=0, maxcnt=0, mincnt=0;
    double maxamp=0, minamp=0;
    for (auto &y : signal)
    {
        if (y>maxamp) maxamp=y;
        else if (y>=maxamp*0.99) maxcnt++;
        if (y<minamp) minamp=y;
        else if (y<=minamp*0.99) mincnt++;
        if (y==0) nullcnt++;
    }
    const int threshold = static_cast<int>(signal.size()) / 50;
    if (maxcnt+mincnt > threshold)
    {
        LogW("SignalAnalyzer: High-amplitude clipping detected");
        return true;
    }
    else if (nullcnt>threshold)
    {
        LogW("SignalAnalyzer: Highly intermittent signal detected (lot of zero amplitudes)");
        return true;
    }
    return false;
}


//-----------------------------------------------------------------------------
//			         Create polygon for drawing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Create a polygon for drawing
///
/// \param powerspec : reference to the power spectrum rendered by the FFT
/// \param poly : reference to a map relating frequency and power (f->I).
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::createPolygon (const FFTWVector &powerspec, FFTPolygon &poly) const
{
    const double fmin = 25;
    const double cents = 10;
    const double factor = pow(2.0,cents/2400);

    size_t fftsize = powerspec.size();
    EptAssert(fftsize>0,"powerspectum has to be non-empty");
    int samplingrate = mAudioRecorder->getSampleRate();
    // Show the partials of the high keys as well. The upper limit is 20 kHz, but
    // always slightly below half of the sampling rate where the FFT ends.
    const double fmax = std::min(20000.0, 0.48 * samplingrate);
    auto q = [fftsize,samplingrate] (double f) { return 2*fftsize*f/samplingrate; };

    double qs1 = q(fmin/factor);
    int q1 = std::max<int>(0, MathTools::roundToInteger(qs1));
    double leftarea = (q1-qs1+0.5)*powerspec[q1];
    double ymax=0, df = samplingrate / 2 / fftsize;
    for (double f=fmin; f<=fmax; f=std::max(f*factor*factor,f+df))
    {
        const double qs2 = q(f*factor);
        const int q2 = std::min<int>(MathTools::roundToInteger(qs2), static_cast<int>(powerspec.size()) - 1);
        double sum=0;
        for (int q=q1+1; q<=q2; ++q) sum += powerspec[q];
        const double rightarea = (q2-qs2+0.5)*powerspec[q2];
        const double y = sum + leftarea - rightarea;
        if (y>ymax) ymax=y;
        poly[f] = y;
        q1=q2; qs1=qs2; leftarea=rightarea;
    }
    if (ymax <= 0) {
        LogW("Power should be nonzero, possibly empty data.");
    } else {
        for (auto &p : poly) p.second /= ymax; // normalize
    }
}


//-----------------------------------------------------------------------------
//                        Identify the selected key
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Identify the selected key.
///
/// The KeyRecognizer has continuously sent messages containing the number
/// of the recognized key. These results have beeen registered by the
/// in the histogram mKeyCount. This function declares a
/// key as selected if more it was recognized for more than 50%.
/// \return Number of the key, -1 if none.
///////////////////////////////////////////////////////////////////////////////

int SignalAnalyzer::identifySelectedKey()
{
    // Take the majority selection from KeyRecognizer
    std::lock_guard<std::mutex> lock(mKeyCountStatisticsMutex);
    if (mKeyCountStatistics.size()==0) return -1;
    auto cmp = [](const std::pair<int,int>& p1, const std::pair<int,int>& p2)
                 { return p1.second < p2.second; };
    auto max = std::max_element(mKeyCountStatistics.begin(),mKeyCountStatistics.end(),cmp);
    if (max->second > static_cast<int>(mKeyCountStatistics.size()/2)) return max->first;

    return -1;
}

//-----------------------------------------------------------------------------
//                    Callback function of the KeyRecognizer
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Callback function of the KeyRecognizer
///
/// This callback function is called by the KeyRecognizer in case of a
/// successful key recognition. Its purpose is to inform the SignalAnalyzer
/// about recognized keys because the SignalAnalyzer keeps track of the
/// statistics. In the end the finally recognized key is declared as the one
/// which hat the majority of individual recognitions. This statistical
/// information is held in mKeyCountStatistics.
/// \param keyIndex : Index of the key
/// \param frequency : Recognized frequency
///////////////////////////////////////////////////////////////////////////////

void SignalAnalyzer::keyRecognized(int keyIndex, double frequency)
{
    EptAssert(mPiano, "Piano has to be set.");

    // While recording, take the keys into account that are already recorded
    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE) keyIndex = assignKey(keyIndex, frequency);

    // the final analysis uses it only if the frequency fits to the selected key
    mRoughFrequency = (keyIndex >= 0 ? frequency : 0);

    if (mAnalyzerRole == ROLE_RECORD_KEYSTROKE)
    {
        // fetch the current key from the statistics
        if (keyIndex >= 0 and keyIndex < mPiano->getKeyboard().getNumberOfKeys())
        {
            std::lock_guard<std::mutex> lock(mKeyCountStatisticsMutex);
            mKeyCountStatistics[keyIndex]++;
        }
        MessageHandler::send<MessagePreliminaryKey>(identifySelectedKey(),frequency);
    }
    else
    {
        // In all other modes only one key is held in the statistics
        std::lock_guard<std::mutex> lock(mKeyCountStatisticsMutex);
        // this is the only key
        mKeyCountStatistics.clear();
        mKeyCountStatistics[keyIndex]++;
        // send it as a preliminary recognized key
        MessageHandler::send<MessagePreliminaryKey>(keyIndex,frequency);
    }
}

////-----------------------------------------------------------------------------
////			write spectrum to disk in XMGRACE-readable format
////-----------------------------------------------------------------------------

//void SignalAnalyzer::WriteFFT (std::string filename, const FFTWVector &fft)
//{
//    std::ofstream os(filename);
//    uint samplingrate = mAudioRecorder->getSampleRate();
//    uint fftsize = fft.size();
//    auto qtof = [samplingrate,fftsize] (int q) { return (double)samplingrate*q/fftsize/2; };
//    os << "@g0 type logy" << std::endl;
//    os << "@    xaxis  label \"FREQUENCY (HZ)\"" << std::endl;
//    os << "@    yaxis  label \"INTENSITY\"" << std::endl;
//    os << "@    subtitle \"SPECTRUM  OF THE RECORDED SIGNAL\"" << std::endl;
//    for (uint q=0; q<fft.size(); ++q) os << qtof(q) << "\t" << fft[q] << std::endl;
//    os.close();
//}

//void SignalAnalyzer::WriteSignal (std::string filename, const FFTWVector &signal)
//{
//    std::ofstream os(filename);
//    int samplingrate = mAudioRecorder->getSampleRate();
//    os << "@    xaxis  label \"TIME (s)\"" << std::endl;
//    os << "@    yaxis  label \"AMPLITUDE\"" << std::endl;
//    os << "@    subtitle \"RECORDED SIGNAL\"" << std::endl;
//    for (uint i=0; i<signal.size(); ++i) os << (double)i/samplingrate << "\t" << signal[i] << std::endl;
//    os.close();
//}
