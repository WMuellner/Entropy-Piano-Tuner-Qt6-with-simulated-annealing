/*****************************************************************************
 * Copyright 2026 Walter Müllner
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
//                  Rating of a recorded key (noise, two pitches)
//=============================================================================

#ifndef RECORDINGRATING_H
#define RECORDINGRATING_H

#include "prerequisites.h"
#include "../piano/key.h"
#include "../piano/piano.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Practical rating of a recorded key
///
/// The rating answers two questions of the person recording a piano:
///
/// 1. Is the recording clear enough? This is the number of partials which are
///    clearly louder than the noise between them. The higher the key the fewer
///    partials exist, therefore fewer are required. In addition, most of the
///    energy has to be in the partials. Otherwise a disturbing noise (coughing,
///    knocking, talking) was recorded together with the key.
///
/// 2. Do the strings of the key sound at different pitches? Then the recorded
///    frequency is only that of the loudest string, and the neighboring strings
///    should be muted. This does not say anything about the recording itself
///    and has no influence on the level.
///
/// Everything is computed from the spectrum, the frequency and the
/// inharmonicity stored with the key. Therefore, it is also available for keys
/// from older files.
///
/// This rating differs from Key::getRecognitionQuality(), which tells how
/// exactly the partials follow the inharmonicity formula and which is still
/// stored in the files.
///////////////////////////////////////////////////////////////////////////////

class EPT_EXTERN RecordingRating
{
public:
    /// Result of the rating
    enum class Level
    {
        NONE,       ///< Nothing recorded
        POOR,       ///< Hardly any partial can be distinguished from the noise
        FAIR,       ///< Usable, but fewer clear partials than desirable or a noise
        GOOD        ///< Enough clear partials
    };

    RecordingRating() {}                        ///< Rating without a recording
    explicit RecordingRating(const Key &key);   ///< Rate a recorded key

    Level  getLevel() const { return mLevel; }  ///< Get the level

    /// Number of partials which are clearly louder than the noise
    int    getClearPartials() const { return mClearPartials; }

    /// Number of clear partials which are needed for a good level
    int    getRequiredPartials() const { return mRequiredPartials; }

    /// Share of the energy which belongs to the partials of the key (0...1)
    double getPartialShare() const { return mPartialShare; }

    /// Was a disturbing noise recorded together with the key?
    bool   isDisturbed() const { return mDisturbed; }

    /// Largest distance between the pitches of the strings in cents, or zero if
    /// only a single pitch was found
    double getPitchDistance() const { return mPitchDistance; }

    /// Is the pitch distance reliable? In the high treble only one or two
    /// partials are left, and two devices did not always agree.
    bool   isPitchDistanceReliable() const { return mPitchDistanceReliable; }

    /// Distance to the pitch of the neighboring keys in cents, zero if unknown
    static double getNeighborDistance (const Piano &piano, int keynumber, double frequency);

private:
    /// Partial found in the spectrum
    struct Partial
    {
        int    index;       ///< Expected position in the spectrum
        double decibel;     ///< Height above the noise in dB
    };

    void findPartials (const Key &key);
    void findPartialShare (const Key &key);
    void findPitchDistance (const Key::SpectrumType &spectrum);

    std::vector<Partial> mPartials;             ///< Partials within the spectrum
    Level  mLevel = Level::NONE;                ///< Resulting level
    int    mClearPartials = 0;                  ///< Number of clear partials
    int    mRequiredPartials = 0;               ///< Partials for a good level
    double mPartialShare = 0;                   ///< Share of the energy in partials
    bool   mDisturbed = false;                  ///< Disturbing noise in the recording
    double mPitchDistance = 0;                  ///< Pitch distance in cents
    bool   mPitchDistanceReliable = true;       ///< Pitch distance is reliable
};

#endif // RECORDINGRATING_H
