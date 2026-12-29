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
//                       Standard tunings algorithm
//=============================================================================

#ifndef STANDARDTUNINGS_H
#define STANDARDTUNINGS_H

#include <string>
#include <vector>

#include "core/calculation/algorithmplugin.h"

// each algorithm has to be in its own namespace to prevent naming conflits
ALGORITHM_H_START(standardtunings)

///////////////////////////////////////////////////////////////////////////////
/// \brief Classical tunings, computed directly without minimizing the entropy
///
/// A tuning consists of two independent choices which are simply added:
///
/// 1. The stretch: the higher partials of a string are slightly too high
///    (inharmonicity B). Therefore, a tuner makes the octaves a little wider
///    than 2:1. The method defines which partials of two keys coincide.
///    "n:m" means that the n-th partial of the lower key coincides with the
///    m-th partial of the upper key.
///
/// 2. The temperament: how the twelve notes are distributed within the octave,
///    given as a deviation from equal temperament with A as reference.
///
/// The result contains no random numbers, so the same recording always gives
/// the same curve. Only the measured inharmonicity is used, not the spectra.
/// If keys are missing, their inharmonicity is estimated.
///////////////////////////////////////////////////////////////////////////////

class StandardTunings : public Algorithm
{
public:
    StandardTunings(const Piano &piano, const AlgorithmFactoryDescription &description);

protected:
    virtual void algorithmWorkerFunction() override final;

private:
    void   estimateInharmonicity ();
    void   estimateSection (int begin, int end);
    double typicalInharmonicity (int keynumber) const;
    double partialInCents (int keynumber, int n) const;
    double intervalStretch (const std::string &method, int keynumber) const;
    std::vector<double> computeStretch (const std::string &method) const;
    std::vector<double> computeTemperament (const std::string &name) const;

    std::vector<double> mInharmonicity;     ///< Smooth inharmonicity B of all keys
    int mNumberOfMeasuredKeys = 0;          ///< Number of keys with a measured B
};

ALGORITHM_H_END(StandardTunings)

#endif // STANDARDTUNINGS_H
