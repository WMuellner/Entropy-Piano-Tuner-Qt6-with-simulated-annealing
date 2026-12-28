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

#ifndef LOGFILE_H
#define LOGFILE_H

#include <QString>

///////////////////////////////////////////////////////////////////////////////
/// \brief Log file containing the messages of all parts of the program
///
/// The program, the core and the algorithms may be separate libraries (this is
/// the case on Windows), each with its own copy of tp3log. The path set by
/// tp3Log::setLogPath is only known to one of them. All copies, however,
/// forward their messages to Qt. Therefore the file is written from here.
///////////////////////////////////////////////////////////////////////////////

namespace LogFile
{
    /// Keep the last log as previous log, open a new one and start logging
    void start(const QString &path);

    /// Path of the log of this session
    QString currentPath();

    /// Path of the log of the last session
    QString previousPath();
}

#endif // LOGFILE_H
