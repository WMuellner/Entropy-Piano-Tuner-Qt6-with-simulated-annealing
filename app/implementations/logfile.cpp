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

#include "logfile.h"

#include <QDebug>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>

namespace
{
// Never deleted, since messages may arrive until the very end of the program
QFile *logFile = nullptr;
QMutex *logMutex = nullptr;
QtMessageHandler defaultHandler = nullptr;

// Called by Qt for each message, from any thread
void writeMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    {
        QMutexLocker lock(logMutex);
        logFile->write(message.toUtf8() + '\n');
        logFile->flush();   // do not lose the last lines in case of a crash
    }

    // keep the usual output, e.g. in Qt Creator
    if (defaultHandler) defaultHandler(type, context, message);
}
}

void LogFile::start(const QString &path)
{
    if (logFile) return;

    logMutex = new QMutex;
    logFile = new QFile(path);

    if (QFile::exists(path))
    {
        QFile::remove(previousPath());
        if (!QFile::rename(path, previousPath())) qWarning() << "Could not keep the previous log";
    }

    if (!logFile->open(QFile::WriteOnly | QFile::Truncate | QFile::Text))
    {
        qWarning() << "Could not open the log file" << path;
        return;
    }
    defaultHandler = qInstallMessageHandler(writeMessage);
}

QString LogFile::currentPath()
{
    return logFile ? logFile->fileName() : QString();
}

QString LogFile::previousPath()
{
    return logFile ? logFile->fileName() + ".old" : QString();
}
