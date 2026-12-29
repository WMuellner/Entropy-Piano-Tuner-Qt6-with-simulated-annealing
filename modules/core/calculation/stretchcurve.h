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
//                  Approximate tuning curve (stretch curve)
//=============================================================================

#ifndef STRETCHCURVE_H
#define STRETCHCURVE_H

#include "prerequisites.h"

#include <functional>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
/// \brief Approximate tuning curve for a given inharmonicity
///
/// The higher partials of a string are slightly too high (inharmonicity). A
/// piano sounds in tune if the partials of octaves coincide, therefore the
/// bass is tuned lower and the treble higher than in the equal temperament.
/// These functions compute this deviation for a known or an assumed
/// inharmonicity, without using the recorded spectra. Used by the algorithm
/// "Pitch Raise" (inharmonicity fitted to the recorded keys) and for the rough
/// tuning without recordings (typical inharmonicity).
///////////////////////////////////////////////////////////////////////////////

namespace stretchcurve
{
/// Inharmonicity B as a function of the key number
using InharmonicityFunction = std::function<double(int)>;

/// Compute the pitch of all keys in cents relative to the equal temperament.
/// Returns an empty vector if there is less than an octave on one side of A4.
EPT_EXTERN std::vector<double> compute (int numberOfKeys, int keyNumberOfA4,
                                        const InharmonicityFunction &inharmonicity);
}

#endif // STRETCHCURVE_H
