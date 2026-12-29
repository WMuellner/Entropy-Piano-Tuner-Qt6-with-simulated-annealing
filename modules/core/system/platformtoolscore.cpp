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

#include "platformtoolscore.h"
#include "core/config.h"
#include "core/system/eptexception.h"

#if defined(_WIN32)
#   ifndef NOMINMAX
#       define NOMINMAX     // windows.h must not define the macros min and max
#   endif
#   include <windows.h>
#elif defined(__APPLE__)
#   include <sys/types.h>
#   include <sys/sysctl.h>
#else
#   include <unistd.h>
#endif

PlatformToolsCore* PlatformToolsCore::mSingletonPtr(nullptr);

PlatformToolsCore::PlatformToolsCore() {
    EptAssert(!mSingletonPtr, "Singleton for platform tools core may not be created.");
    mSingletonPtr = this;
}

PlatformToolsCore *PlatformToolsCore::getSingleton() {
    return mSingletonPtr;
}

MidiAdapterPtr PlatformToolsCore::createMidiAdapter() const
{
    return std::make_shared<MidiAdapter>();
}

// Size of the main memory in bytes, 0 if it cannot be determined.
// Qt has no function for this, therefore each system is asked directly.
unsigned long long PlatformToolsCore::getInstalledPhysicalMemoryInB() const {
#if defined(_WIN32)
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    return GlobalMemoryStatusEx(&status) ? status.ullTotalPhys : 0;
#elif defined(__APPLE__)
    unsigned long long size = 0;
    size_t length = sizeof(size);
    return sysctlbyname("hw.memsize", &size, &length, nullptr, 0) == 0 ? size : 0;
#else
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGESIZE);
    if (pages < 0 || pageSize < 0) {return 0;}
    return static_cast<unsigned long long>(pages) * static_cast<unsigned long long>(pageSize);
#endif
}
