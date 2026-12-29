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
//                          Calculation manager
//=============================================================================

#include "calculationmanager.h"

#include <array>
#include <iostream>
#include <cmath>
#include <regex>

#include <QCoreApplication>
#include <QDir>

#include "../config.h"
#include "../system/log.h"
#include "../system/timer.h"
#include "../messages/messagehandler.h"
#include "../messages/messagecaluclationprogress.h"
#include "../messages/messagechangetuningcurve.h"
#include "algorithmfactory.h"
#include "algorithminformationparser.h"

//-----------------------------------------------------------------------------
//                               Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor, resets member variables
///////////////////////////////////////////////////////////////////////////////

CalculationManager::CalculationManager()
{
}

CalculationManager::~CalculationManager()
{
    stop();
    unloadAllAlgorithms();
}

std::unique_ptr<CalculationManager> &CalculationManager::getSingletonPtr()
{
    static std::unique_ptr<CalculationManager> mInstance;
    return mInstance;
}

CalculationManager &CalculationManager::getSingleton()
{
    if (!getSingletonPtr()) {
        getSingletonPtr().reset(new CalculationManager);
    }

    return *getSingletonPtr();
}

void CalculationManager::selfDelete() {
    getSingletonPtr().reset();
}

void CalculationManager::loadAlgorithms()
{
    // relative paths refer to the current working directory
    QStringList search_dirs = {
        "algorithms",
        "../algorithms"
    };

#if defined(EPT_ALGORITHMS_DIR)
    // add ept algorithms install dir
    search_dirs.append(EPT_ALGORITHMS_DIR);
#endif
#if defined(__unix)
    // add system directories on unix systems
    search_dirs.append("/usr/lib/entropypianotuner/algorithms");
    search_dirs.append("/usr/lib64/entropypianotuner/algorithms");
    search_dirs.append(QDir::homePath() + "/.entropypianotuner/algorithms");
#endif

    // add current executable dir (required when starting with wrong working dir)
    search_dirs.append(QCoreApplication::applicationDirPath() + "/algorithms");

    loadAlgorithms(search_dirs);

}

void CalculationManager::loadAlgorithms(const QStringList &algorithmsDirs)
{
#ifdef EPT_NO_SHARED_ALGORITHMS
    (void)algorithmsDirs;  // empty function
#else

    auto parse_version = [](const std::string &str, int &major, int &minor, int &patch) {
        try {
            std::array<int *, 3> v_out = {{&major, &minor, &patch}};

            const std::string regex_str = "(([0-9]+)\\.)?(([0-9]+)\\.)?([0-9]+)";
            std::regex reg(regex_str);
            std::smatch pieces_match;

            EptAssert(std::regex_match(str, pieces_match, reg), "RegEx must match.");

            int out_index = 0;
            for (size_t i = 1; i < pieces_match.size(); ++i) {
                std::string m = pieces_match[i];
                if (m.find(".") != std::string::npos) {continue;}

                *v_out[out_index] = std::atoi(m.c_str());
                ++out_index;
            }
        } catch (const std::regex_error &e) {
            LogE("Regex Error (code %d): %s", e.code(), e.what());
        }
    };

    // different search paths can lead to the same directory, which is read only once
    QStringList visitedDirs;

    for (const QString &algorithmsDir : algorithmsDirs) {
        const QDir dir(algorithmsDir);
        if (!dir.exists()) {
            LogI("Algorithm plugins directory at '%s' could not be opened.", qUtf8Printable(algorithmsDir));
            continue;
        } else if (visitedDirs.contains(dir.canonicalPath())) {
            continue;
        } else {
            visitedDirs.append(dir.canonicalPath());
            LogI("Loading algorithms from '%s'", qUtf8Printable(algorithmsDir));
        }
        const QStringList entries = dir.entryList(QDir::Files, QDir::Name);
        for (const QString &entry : entries) {
            // absolute path, so that the system does not search other directories
            const QString filename = dir.absoluteFilePath(entry);
            // checks the file name for the library suffix of the platform
            if (QLibrary::isLibrary(filename)) {
                LogI("Reading algorithm %s", qUtf8Printable(filename));

                SharedLibraryPtr lib(new SharedLibrary(filename));
                if (lib->is_open()) {

                    // Get plugin descriptor and exports
                    AlgorithmPluginDetails* info;
                    if (!lib->sym("exports", reinterpret_cast<void**>(&info))) {
                        LogW("Symbol lookup error.");
                        continue;
                    }

                    // loaded info
                    LogI("Algorithm Info: API Version = %i, "
                         "File Name = %s, "
                         "Class Name = %s, "
                         "Plugin Name = %s, "
                         "Plugin Version = %s ",
                         info->apiVersion,
                         info->fileName,
                         info->className,
                         info->description.getAlgorithmName().c_str(),
                         info->description.getVersion().c_str());

                    // API Version checking
                    if (info->apiVersion != ALGORITHM_PLUGIN_API_VERSION) {
                        LogW("Plugin ABI version mismatch. Expected %i, got %i.",
                             ALGORITHM_PLUGIN_API_VERSION, info->apiVersion);
                        continue;
                    }

                    int cmajor = 0, cminor = 0, cpatch = 0;
                    int nmajor = 0, nminor = 0, npatch = 0;
                    // check if algorithms already exists
                    if (hasAlgorithm(info->description.getAlgorithmName())) {
                        // check version
                        parse_version(info->description.getVersion(), nmajor, nminor, npatch);
                        parse_version(getAlgorithmFactoryDescriptionById(info->description.getAlgorithmName()).getVersion(), cmajor, cminor, cpatch);

                        if (nmajor > cmajor || (nmajor == cmajor && nminor > cminor) || (nmajor == cmajor && nminor == cminor && npatch > cpatch)) {
                            LogI("Overwriting algorithm with newer version");
                        } else {
                            LogI("Algorithm already present, skipping.");
                            continue;
                        }
                    }

                    // Instantiate the plugin
                    // Upon first call the AlgorithmFactory will register itself in the constructor
                    // to the CalculationManager
                    AlgorithmFactoryBase *factory = reinterpret_cast<AlgorithmFactoryBase*>(info->factoryFunc());

                    // store lib
                    this->registerFactory(factory->getDescription().getAlgorithmName(), factory);
                    mLoadedAlgorithmLibraries.push_back(lib);
                } else {
                    LogW("Algorithm could not be added.");
                }
            }
        }
    }
#endif
}

void CalculationManager::unloadAllAlgorithms() {
#ifdef EPT_SHARED_ALGORITHMS
    mLoadedAlgorithmLibraries.clear();
#endif
}

//-----------------------------------------------------------------------------
//                           Start calculation
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Start the calculation thread. By calling this function, the current
/// piano is passed by reference and copied to the local mPiano member variable.
/// \param piano : Reference to the piano instance.
///////////////////////////////////////////////////////////////////////////////

void CalculationManager::start(const Piano &piano)
{
    // stop the old algorithm to be sure
    stop();

    // create and start new algorithm
    mCurrentAlgorithm = mAlgorithms[getCurrentAlgorithmInformation()->getId()]->createAlgorithm(piano);
    mCurrentAlgorithm->start();
}


//-----------------------------------------------------------------------------
//                             Stop calculation
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Stop the calculation thread.
///////////////////////////////////////////////////////////////////////////////

void CalculationManager::stop()
{
    if (mCurrentAlgorithm) {
        mCurrentAlgorithm->stop();
        mCurrentAlgorithm.reset();
    }
}

void CalculationManager::registerFactory(const std::string &name, AlgorithmFactoryBase* factory)
{
    if (mAlgorithms.count(name) == 1) {
        EPT_EXCEPT(EptException::ERR_DUPLICATE_ITEM, "An algorithm with name '" + name + "' already exists.");
    }

    mAlgorithms[name] = factory;
}

std::shared_ptr<const AlgorithmInformation> CalculationManager::loadAlgorithmInformation(const std::string &algorithmName) const
{
    // open the xml file for this algorithm and return the information in the current language
    AlgorithmInformationParser parser;
    return parser.parse(getAlgorithmFactoryDescriptionById(algorithmName));
}

bool CalculationManager::hasAlgorithm(const std::string &id) const {
    return mAlgorithms.count(id) == 1;
}

std::string CalculationManager::getDefaultAlgorithmId() const {
    // Used for an empty piano, as long as neither the user nor an opened file has
    // selected an algorithm.
    // Keep it in line with the first entry of the list in the algorithm dialog.
    EptAssert(hasAlgorithm("humantunersa"), "Default algorithm does not exits.");
    return "humantunersa";
}

const AlgorithmFactoryDescription &CalculationManager::getAlgorithmFactoryDescriptionById(const std::string &id) const {
    EptAssert(hasAlgorithm(id), "Algorithm does not exist");
    return mAlgorithms.at(id)->getDescription();
}

const std::shared_ptr<const AlgorithmInformation> CalculationManager::getCurrentAlgorithmInformation() {
    if (!mCurrentAlgorithmInformation) {
        // load default
        LogI("Loading default algorithm information");
        mCurrentAlgorithmInformation = loadAlgorithmInformation(getDefaultAlgorithmId());
    }
    return mCurrentAlgorithmInformation;
}
