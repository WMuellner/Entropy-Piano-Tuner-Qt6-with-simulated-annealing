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

#ifndef LOG_H
#define LOG_H

#include <QMessageLogger>
#include <QDebug>
#include <QString>
#include "../config.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Logging with printf-style format strings, e.g. LogI("Key %d", key)
///
/// The messages are passed to Qt, which works in the same way on all
/// platforms. The app writes them to the log file, see
/// app/implementations/logfile.h. Each line consists of a letter for the
/// level (D, I, W or F), the source file, the line number and the text.
/// LOG_LEVEL in config.h defines which levels are logged.
///////////////////////////////////////////////////////////////////////////////

// Log level range check
#if LOG_LEVEL < 1 || LOG_LEVEL > 5
#   error Log level has to be in [1, 5], see config.h
#endif

// Pass a message to Qt. qtLevel: debug, info, warning or critical
#define EPT_LOG(qtLevel, letter, ...) \
    {QMessageLogger(__FILE__, __LINE__, Q_FUNC_INFO).qtLevel().noquote().nospace() \
        << letter " " << __FILE__ << " (" << __LINE__ << "): " << QString::asprintf(__VA_ARGS__);}

// Level switched off: the compiler still checks the message, but nothing is executed
#define EPT_LOG_OFF(...) {if (false) {(void)QString::asprintf(__VA_ARGS__);}}

#if LOG_LEVEL <= 1
#   define LogV(...) EPT_LOG(debug, "D", __VA_ARGS__)
#else
#   define LogV(...) EPT_LOG_OFF(__VA_ARGS__)
#endif

#if LOG_LEVEL <= 2
#   define LogD(...) EPT_LOG(debug, "D", __VA_ARGS__)
#else
#   define LogD(...) EPT_LOG_OFF(__VA_ARGS__)
#endif

#if LOG_LEVEL <= 3
#   define LogI(...) EPT_LOG(info, "I", __VA_ARGS__)
#else
#   define LogI(...) EPT_LOG_OFF(__VA_ARGS__)
#endif

#if LOG_LEVEL <= 4
#   define LogW(...) EPT_LOG(warning, "W", __VA_ARGS__)
#else
#   define LogW(...) EPT_LOG_OFF(__VA_ARGS__)
#endif

#if LOG_LEVEL <= 5
#   define LogE(...) EPT_LOG(critical, "F", __VA_ARGS__)
#else
#   define LogE(...) EPT_LOG_OFF(__VA_ARGS__)
#endif

#endif // LOG_H
