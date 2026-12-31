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

#ifndef ALGORITHM_H
#define ALGORITHM_H

#include <chrono>
#include <vector>

#include "../prerequisites.h"
#include "../system/simplethreadhandler.h"
#include "../system/log.h"
#include "../piano/piano.h"

#include "algorithmfactorydescription.h"

////////////////////////////////////////////////////////////////////////
/// \brief The Algorithm class is a basic abstract class for any
///        tuning algorithm
///
/// It creates a copy of the actual Piano in mPiano. The algorithm is
/// allowed to change this data arbitrarily. By keeping a copy we hope
/// to increase the security and stability of the implementation.
///
/// The settings are copied as well. Read them from mSettings, so that changes
/// in the dialog do not affect a running calculation. Results are written to
/// mParameters, where the dialog displays them.
////////////////////////////////////////////////////////////////////////

class EPT_EXTERN Algorithm : public SimpleThreadHandler
{
public:
    Algorithm(const Piano &piano, const AlgorithmFactoryDescription &description);
    virtual ~Algorithm() {}

    virtual void workerFunction() override final
    {
        workerFunction_impl();
    }


protected:
    void workerFunction_impl();
    virtual void algorithmWorkerFunction() = 0;

    void updateTuningCurve(int keynumber, double frequency);

    bool terminateThread() { return cancelThread(); }

    void  showCalculationProgress   (double fraction);
    void  showCalculationProgress   (const Key &key, double start=0, double range=1);
    void  showUnknownDuration       ();
    void  updateRunTime             ();
    void  updateTuningMetrics       (const std::vector<double> &temperament = {});


protected:
    using Keys = Keyboard::Keys;
    using SpectrumType = Key::SpectrumType;
    const size_t NumberOfBins = Key::NumberOfBins;

    Piano mPiano;               ///< Copy of the piano
    const AlgorithmFactoryDescription &mFactoryDescription;
    SingleAlgorithmParametersPtr mParameters;       ///< Shared with the dialog, only used to publish results
    const SingleAlgorithmParameters mSettings;      ///< Copy of the settings at the start, valid for the whole run

    Keyboard& mKeyboard;        ///< Reference to the keyboard
    Keys& mKeys;                ///< Reference to the keys
    const int mNumberOfKeys;    ///< The number of keys
    const int mKeyNumberOfA4;   ///< Number of A4

private:
    void  computeTuningMetrics      (const std::vector<double> &frequencies,
                                     const std::vector<double> &temperament,
                                     const std::string &suffix);
    void  setResultParameter        (const std::string &id, double value);

    std::chrono::steady_clock::time_point mStartTime; ///< Start of the calculation
    double mRunTime = -1;       ///< Last run time written to the parameters (in s)
};

#endif // ALGORITHM_H
