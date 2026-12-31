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
//              Common base of the entropy minimizing algorithms
//=============================================================================

#ifndef ENTROPYALGORITHM_H
#define ENTROPYALGORITHM_H

#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "algorithm.h"
#include "../messages/messagelistener.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Common base class of all algorithms which minimize the entropy
///
/// This class contains everything that does not depend on the search method:
/// the auditory preprocessing, the initial tuning curve, the accumulator, the
/// limits of the pitches, the manual changes made by the user, the fast
/// computation of the entropy and the systematic search. A derived
/// algorithm implements minimizeEntropy() and getTolerance().
///
/// The most important member variable is the mAccumulator, where the spectra
/// are added up. The purpose of the accumulator is to save time. Instead of
/// computing the sum of all spectra after each Monte Carlo step again, we
/// simply subtract the previous and add the new spectrum of the modified
/// key alone.
///
/// The class is part of the core, because the algorithms are separate
/// libraries on some platforms and linked statically on others.
///////////////////////////////////////////////////////////////////////////////

class EPT_EXTERN EntropyAlgorithm : public Algorithm, public MessageListener
{
public:
    EntropyAlgorithm(const Piano &piano, const AlgorithmFactoryDescription &description);
    virtual ~EntropyAlgorithm() {}

    static void setTuningCurveHidden(bool hidden);

protected:
    using SpectrumType = Key::SpectrumType;
    using Keys = Keyboard::Keys;
    const int NumberOfBins = Key::NumberOfBins;

    // To be implemented by the algorithms:

    /// Search for the tuning curve with the lowest entropy
    virtual void minimizeEntropy () = 0;
    /// Allowed deviation from the initial tuning curve in cents
    virtual int getTolerance (int keynumber) = 0;
    /// Called at the beginning of each phase of the preparation
    virtual void showPhase (const std::string &) {}

    void handleMessage(MessagePtr m) override final;
    void algorithmWorkerFunction() override;

    /// Convert frequency to array index in cent spacing
    static double ftom (double f) { return Key::FrequencyToRealIndex(f); }
    /// Convert array index in cent spacing to frequency in Hz
    static double mtof (int m)    { return Key::IndexToFrequency(m); }

    bool performAuditoryPreprocessing();
    void ComputeInitialTuningCurve ();
    void setPitchesToInitialCurve();

    void updateTuningcurve (int keynumber);
    void updateTuningcurve ();
    void clear();
    double getElement(SpectrumType &spectrum, int m);
    void addToAccumulator (SpectrumType &spectrum, int shift, double intensity);
    void modifySpectralComponent (int keynumber, int pitch);
    void setAllSpectralComponents();

    bool applyManualChanges(const std::function<bool(int)> &isKeyEditable); ///< Apply pending manual changes

    // Fast computation of the entropy after the change of a single key.
    // Call findSpectralSections() once after the preprocessing.

    void   findSpectralSections();
    double resetEntropy();
    double recomputeEntropy();
    bool   isEntropyComputable();
    double updateRecordedEntropy();
    double computeTrialEntropy(int keynumber, int pitch);
    void   acceptTrial();

    bool isKeyEditable(int k);
    void showCurrentState(double H, bool force = false);
    void runSystematicSearch();                         ///< Deterministic search, key by key

    double cubicEnvelope(int keynumber, double A0, double A2,
                         double A4, double A6, double A7) const;
    double getMaxDeviationFromET(int keynumber);
    bool   isPitchWithinBounds(int keynumber, int pitch);

    double getRecordedPitchET440(int keynumber);        ///< Get recorded pitch
    int    getRecordedPitchET440AsInt(int keynumber);   ///< Get recorded pitch
    int    getPitchET440(int keynumber, double f);      ///< Get pitch from frequency

    // only for development:
    void writeAccumulator(std::string filename);
    void writeSpectrum(int k, std::string filename, int pitch=0);

protected:
    SpectrumType mAccumulator;          ///< Accumulator holding the sum of all spectra
    std::vector<int> mPitch;            ///< Vector of pitches (in cents)
    std::vector<double> mInitialPitch;  ///< Vector of initial pitches
    int mLowerCutoff;                   ///< Lower cutoff for fluctuations
    int mUpperCutoff;                   ///< Upper cutoff for fluctuations
    std::vector<double> mEntropyTerms;  ///< a*log(a) for all elements a of the accumulator
    double mEntropyTermSum = 0;         ///< Sum of mEntropyTerms
    double mIntensitySum = 0;           ///< Sum of the accumulator

private:
    struct Section { int begin, end; };     ///< Range of bins, end not included

    std::vector<std::vector<Section>> mSections; ///< Non-vanishing sections of the spectra of all keys
    int mTrialKey = 0;                  ///< Key of the last trial, see computeTrialEntropy()
    int mTrialPitch = 0;                ///< Pitch of the last trial
    double mTrialTermSum = 0;           ///< Value of mEntropyTermSum if the trial is accepted
    double mTrialIntensitySum = 0;      ///< Value of mIntensitySum if the trial is accepted
    std::vector<Section> mTrialSections;    ///< Bins changed by the last trial
    std::vector<double> mTrialIntensities;  ///< New accumulator values of these bins
    std::vector<double> mTrialTerms;        ///< New values of mEntropyTerms of these bins
    std::chrono::steady_clock::time_point mLastDisplay; ///< Time of the last curve update
#if defined(__ANDROID__)
    std::chrono::steady_clock::time_point mLastEntropyDisplay; ///< Time of the last entropy update
#endif

    std::mutex mManualChangesMutex;     ///< Protects mManualChanges (GUI thread writes, worker thread reads)
    std::map<int,double> mManualChanges;///< Pending manual changes by the user: key number -> frequency
};

#endif // ENTROPYALGORITHM_H
