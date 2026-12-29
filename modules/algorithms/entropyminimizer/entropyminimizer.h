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

#ifndef ENTROPYMINIMIZER_H
#define ENTROPYMINIMIZER_H

#include "core/calculation/algorithmplugin.h"
#include "core/calculation/entropyalgorithm.h"
#include <random>

/// Namespace for all entropy minimizer components
ALGORITHM_H_START(entropyminimizer)

///////////////////////////////////////////////////////////////////////////////
/// \brief Iterative entropy minimization algorithm
///
/// Random or systematic search which only accepts changes lowering the
/// entropy. Preprocessing, initial curve and limits: see EntropyAlgorithm.
///////////////////////////////////////////////////////////////////////////////


class EntropyMinimizer : public EntropyAlgorithm
{
public:
    EntropyMinimizer(const Piano &piano, const AlgorithmFactoryDescription &description);
    ~EntropyMinimizer(){};

protected:
    void minimizeEntropy () override final;
    int getTolerance (int keynumber) override final;

private:
    void setActiveSpectralComponents(int minKey, int maxKey);

    void runZeroTempStage(int minActiveKey,
                          int maxActiveKey,
                          int lockMinKey,
                          int lockMaxKey,
                          bool fullAccumulator,
                          std::mt19937 &generator,
                          int stepsToFinish,
                          double initialMethodRatio);
};

ALGORITHM_H_END(EntropyMinimizer)


#endif // ENTROPYMINIMIZER_H
