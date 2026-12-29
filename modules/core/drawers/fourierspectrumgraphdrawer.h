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
//            Drawer for drawing the spectrum with the peak markers
//=============================================================================

#ifndef FOURIERSPECTRUMGRAPHDRAWER_H
#define FOURIERSPECTRUMGRAPHDRAWER_H

#include "prerequisites.h"
#include "drawerbase.h"
#include "../piano/keyboard.h"
#include "../messages/messagelistener.h"
#include "../analyzers/signalanalyzer.h"

#include <string>
#include <utility>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
/// \brief The FourierSpectrumGraphDrawer class
///
/// This class is drawing the spectrum (the red curve) and if available the
/// peak markers on top of it. If a pitch has been computed for the selected key,
/// the red curve is shifted to this pitch, and a blue curve shows the original
/// recording. There are two different axes: the keyboard axis is aligned with
/// the keyboard below, the overtone axis shows the partials of a single key.
///
/// The FourierSpectrumGraphDrawer is completely driven by messages.
///////////////////////////////////////////////////////////////////////////////

class EPT_EXTERN FourierSpectrumGraphDrawer : public DrawerBase, public MessageListener
{
public:
    static const double updateInterval;     ///< Update interval at least 1 sec

    enum RoleType                           ///< Roles of the items used here
    {
        ROLE_GLOBAL   = 1,                  ///< Global elements
        ROLE_CHART    = 2,                  ///< Chart items (polygons)
        ROLE_PEAK     = 4                   ///< Peak markers
    };

public:
    FourierSpectrumGraphDrawer(GraphicsViewAdapter *graphics);
    ~FourierSpectrumGraphDrawer() {}        ///< Empty destructor

    void setOvertoneView(bool enabled);     // Switch between keyboard and overtone axis

protected:
    virtual void draw() override final;
    virtual void clear() override final;
    virtual void handleMessage(MessagePtr m) override;
    void updateSpectrum();

    /// \brief Called whenever the axis changes between keyboard and overtones
    /// \param active : true if the overtone axis is used
    virtual void overtoneAxisChanged(bool active) { (void)active; }

private:
    void updateLiveFundamental();           // Follow the fundamental while recording
    static std::pair<double, double> estimateFundamental(const FFTPolygon &polygon,
                                                         double fExpected, double B);
    static std::vector<int> findPartials(const Key &key);  // Locate the partials for the markers
    void drawKeyboardGrid();                // Grid lines of the keyboard axis
    void drawOvertoneGrid();                // Numbered lines of the overtone axis
    bool updateOvertoneAxis();              // Determine the section to be shown
    double getXPosition(double f) const;    // Map frequency to x coordinate
    double getYPosition(double v) const;    // Map normalized intensity to y coordinate

    double mConcertPitch;                   ///< Target freuqency of A4
    int mKeyNumberOfA4;                     ///< Index of A4 key
    int mNumberOfKeys;                      ///< Total number of keys
    int mSamplingRate;                      ///< copy of sample rate
    OperationMode mCurrentOperationMode;    ///< Current mode of operation
    std::shared_ptr<FFTPolygon> mPolygon;   ///< Shared pointer to spectral polygon
    std::shared_ptr<Key> mKey;              ///< Shared pointer to selected key, holding the peaks
    const Key *mSelectedKey;                ///< Pointer to currently selected key on keyboard
    int mSelectedKeyIndex;                  ///< Index of currently selected key (-1 if none)
    int mFinalKeyIndex;                     ///< Index of the key held by mKey (-1 if none)
    bool mOvertoneView;                     ///< Overtone view switched on by the user
    bool mOvertoneAxis;                     ///< Overtone axis in use (requires a known key)
    int mOvertoneKeyIndex;                  ///< Key shown on the overtone axis
    std::vector<std::string> mNoteNames;    ///< Names of all keys
    double mOvertoneF1;                     ///< Fundamental frequency of this key in Hz
    double mOvertoneMin;                    ///< Left edge in multiples of the fundamental
    double mOvertoneMax;                    ///< Right edge in multiples of the fundamental
    const Piano *mPiano;                    ///< Pointer to the piano (nullptr if none)
    int mLiveKeyIndex;                      ///< Key belonging to mLiveF1 (-1 if none)
    double mLiveF1;                         ///< Fundamental of the key sounding right now in Hz
};

#endif // FOURIERSPECTRUMGRAPHDRAWER_H
