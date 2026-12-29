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
#include "core/calculation/entropyalgorithm.h"
#include <random>
#include <string>

/// Namespace for all human tuner "sa" components
ALGORITHM_H_START(humantunersa)

///////////////////////////////////////////////////////////////////////////////
/// \brief Iterative entropy minimization algorithm
///
/// Simulated annealing followed by a systematic search. Preprocessing,
/// initial curve and limits: see EntropyAlgorithm.
///////////////////////////////////////////////////////////////////////////////


class HumanTunerSA : public EntropyAlgorithm
{
public:
    HumanTunerSA(const Piano &piano, const AlgorithmFactoryDescription &description);
    ~HumanTunerSA(){};

protected:
    void algorithmWorkerFunction() override final;
    void minimizeEntropy () override final;
    int getTolerance (int keynumber) override final;
    void showPhase (const std::string &phase) override final;

private:
    void runAnnealing(std::mt19937 &generator);
};

ALGORITHM_H_END(HumanTunerSA)


#endif // HUMANTUNERSA_H
