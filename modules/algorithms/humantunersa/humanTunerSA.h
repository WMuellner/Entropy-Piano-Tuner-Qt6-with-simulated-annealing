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
//                       Iterative entropy minimization
//=============================================================================

#ifndef HUMANTUNERSA_H
#define HUMANTUNERSA_H

#include "core/calculation/algorithmplugin.h"
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <random>

/// Namespace for all human tuner "sa" components
ALGORITHM_H_START(humantunersa)

///////////////////////////////////////////////////////////////////////////////
/// \brief Iterative entropy minimization algorithm
///
/// This class is at the center of the entropy piano tuner, i.e. it carries
/// out the actual tuning procedure.
///
/// The most important member variable is the mAccumulator, where the spectra
/// are added up. The purpose of the accumulator is to save time. Instead of
/// computing the sum of all spectra after each Monte Carlo step again, we
/// simply subtract the previous and add the new spectrum of the modified
/// key alone.
///////////////////////////////////////////////////////////////////////////////


class HumanTunerSA : public Algorithm, public MessageListener
{
public:
    HumanTunerSA(const Piano &piano, const AlgorithmFactoryDescription &desciption);
    ~HumanTunerSA(){};

protected:
    virtual void handleMessage(MessagePtr m) override final;
    void algorithmWorkerFunction() override final;

private:
    bool performAuditoryPreprocessing();

    void ComputeInitialTuningCurve ();
    void minimizeEntropy ();

    using SpectrumType = Key::SpectrumType;
    using Keys = Keyboard::Keys;
    const int NumberOfBins = Key::NumberOfBins;

private:

    /// Convert frequency to array index in cent spacing
    static double ftom (double f) { return Key::FrequencyToRealIndex(f); }
    /// Convert array index in cent spacing to frequency in Hz
    static double mtof (int m)    { return Key::IndexToFrequency(m); }

    void updateTuningcurve (int keynumber);
    void updateTuningcurve ();
    void clear();
    double getElement(SpectrumType &spectrum, int m);
    void addToAccumulator (SpectrumType &spectrum, int shift, double intensity);
    void modifySpectralComponent (int key, int pitch);
    void setAllSpectralComponents();

    struct Section { int begin, end; };     ///< Range of bins, end not included

    void   findSpectralSections();
    double resetEntropy();
    double computeTrialEntropy(int keynumber, int pitch);
    void   acceptTrial();

    bool isKeyEditable(int k);
    void showCurrentState(double H, bool force = false);
    void runAnnealing(std::mt19937 &generator);
    void runFinalSearch();

    int    getTolerance (int keynumber);
    double getMaxDeviationFromET(int keynumber);               // <--- NEW: hard upper limit relative to ET
    bool   isPitchWithinBounds(int keynumber, int pitch);      // <--- NEW: combined check

    double computeEntropy();

private:
    SpectrumType mAccumulator;          ///< Accumulator holding the sum of all spectra
    std::vector<int> mPitch;            ///< Vector of pitches (in cents)
    std::vector<double>mInitialPitch;   ///< Vector of initial pitches
    int mLowerCutoff;                   ///< Lower cutoff for fluctuations
    int mUpperCutoff;                   ///< Upper cutoff for fluctuations

    std::vector<std::vector<Section>> mSections; ///< Non-vanishing sections of the spectra of all keys
    std::vector<double> mEntropyTerms;  ///< a*log(a) for all elements a of the accumulator
    double mEntropyTermSum = 0;         ///< Sum of mEntropyTerms
    double mIntensitySum = 0;           ///< Sum of the accumulator
    int mTrialKey = 0;                  ///< Key of the last trial, see computeTrialEntropy()
    int mTrialPitch = 0;                ///< Pitch of the last trial
    double mTrialTermSum = 0;           ///< Value of mEntropyTermSum if the trial is accepted
    double mTrialIntensitySum = 0;      ///< Value of mIntensitySum if the trial is accepted
    std::vector<Section> mTrialSections;    ///< Bins changed by the last trial
    std::vector<double> mTrialIntensities;  ///< New accumulator values of these bins
    std::vector<double> mTrialTerms;        ///< New values of mEntropyTerms of these bins
    std::chrono::steady_clock::time_point mLastDisplay; ///< Time of the last curve update

    std::mutex mManualChangesMutex;     ///< Protects mManualChanges (GUI thread writes, worker thread reads)
    std::map<int,double> mManualChanges;///< Pending manual changes by the user: key number -> frequency

    bool applyManualChanges(const std::function<bool(int)> &isKeyEditable); ///< Apply pending manual changes

    double getRecordedPitchET440(int keynumber);               ///< Get recorded pitch
    int    getRecordedPitchET440AsInt(int keynumber);          ///< Get recorded pitch
    int getPitchET440(int keynumber, double f);                ///< Get pitch from frequ

protected:
    // only for development:
    void writeAccumulator(std::string filename);
    void writeSpectrum(int k, std::string filename, int pitch=0);
};

ALGORITHM_H_END(HumanTunerSA)


#endif // HUMANTUNERSA_H
