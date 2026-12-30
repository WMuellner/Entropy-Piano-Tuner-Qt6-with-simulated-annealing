#ifndef MESSAGESIGNALANALYSIS_H
#define MESSAGESIGNALANALYSIS_H

#include "message.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Message sent whenever the data associated with a single key changes.
///////////////////////////////////////////////////////////////////////////////

class MessageSignalAnalysis : public Message
{
public:
    enum class Status {
        STARTED,
        ENDED
    };

    enum class Result {
        SUCCESSFULL,
        INVALID,            ///< the detected key is not the selected key
        NOT_RECOGNIZED,     ///< the sound could not be analyzed
        NO_TONE,            ///< a noise, for example a cough, but no piano tone
        DISCARDED           ///< the user muted the microphone while recording
    };

    MessageSignalAnalysis(Status status, Result result = Result::SUCCESSFULL, int invalidAttempts = -1,
                          int detectedKey = -1, int selectedKey = -1)
        : Message(Message::MSG_SIGNAL_ANALYSIS)
        , mStatus(status)
        , mResult(result)
        , mInvalidAttempts(invalidAttempts)
        , mDetectedKey(detectedKey)
        , mSelectedKey(selectedKey) {

    }

    Status status() const {return mStatus;}
    Result result() const {return mResult;}
    int invalidAttempts() const {return mInvalidAttempts;}
    int detectedKey() const {return mDetectedKey;}      ///< Number of the key, -1 if unknown
    int selectedKey() const {return mSelectedKey;}      ///< Number of the key, -1 if none

private:
    const Status mStatus;
    const Result mResult;
    const int mInvalidAttempts;
    const int mDetectedKey;
    const int mSelectedKey;

};

#endif // MESSAGESIGNALANALYSIS_H
