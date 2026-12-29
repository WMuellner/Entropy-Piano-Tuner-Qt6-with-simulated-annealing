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

#include "stretchcurve.h"

#include <cmath>

#include "../math/mathtools.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the stretch curve
///
/// The curve is linear from A3 to A5. Starting there, it is continued octave by
/// octave, by a mixture of 4:2 and 2:1 octaves in the treble and of 4:2 and
/// 10:5 octaves in the bass. An n:m octave means that the n-th partial of the
/// lower key coincides with the m-th partial of the upper key.
/// \param numberOfKeys : Number of keys
/// \param keyNumberOfA4 : Index of A4, whose pitch is zero
/// \param inharmonicity : Inharmonicity B as a function of the key number
/// \return Pitch of all keys in cents, empty if the keyboard is too small
///////////////////////////////////////////////////////////////////////////////

std::vector<double> stretchcurve::compute (int numberOfKeys, int keyNumberOfA4,
                                           const InharmonicityFunction &inharmonicity)
{
    // We need more than an octave on both sides of A4
    if (keyNumberOfA4<=13 or numberOfKeys-keyNumberOfA4<=13) return {};

    std::vector<double> pitch(numberOfKeys,0);

    // Expected stretch deviation of the n-th partial of a given key in cents
    auto cents = [&inharmonicity] (int keynumber, int n)
    { return 600.0  / MathTools::LOG2 *
                log((1+n*n*inharmonicity(keynumber)) /
                    (1+inharmonicity(keynumber))); };

    // Define a linear section of the curve in the middle
    const int numberA3 = keyNumberOfA4-12;
    const int numberA4 = keyNumberOfA4;
    const int numberA5 = keyNumberOfA4+12;
    const double pitchA5 = 0.5*cents(numberA4,3)+0.5*cents(numberA4,2);
    const double pitchA3 = cents(numberA4,2)-cents(numberA3,4);
    for (int k=numberA3; k<numberA4; ++k)    pitch[k] = pitchA3*(numberA4-k)/12.0;
    for (int k=numberA4+1; k<=numberA5; ++k) pitch[k] = pitchA5*(k-numberA4)/12.0;

    // Extend the curve to the right by iteration
    for (int k=numberA5+1; k<numberOfKeys; k++)
    {
        const double pitch42 = pitch[k-12] + cents(k-12,4) -cents(k,2);
        const double pitch21 = pitch[k-12] + cents(k-12,2);
        pitch[k] = 0.3*pitch42 + 0.7*pitch21;
    }

    // Extend the curve to the left by iteration
    for (int k=numberA3-1; k>=0; k--)
    {
        const double pitch42 = pitch[k+12] + cents(k+12,2) -cents(k,4);
        const double pitch105 = pitch[k+12] + cents(k+12,5) -cents(k,10);
        const double fraction = 1.0*k/numberA3;
        pitch[k] = pitch42*fraction+pitch105*(1-fraction);
    }
    return pitch;
}
