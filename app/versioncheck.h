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

#ifndef VERSIONCHECK_H
#define VERSIONCHECK_H

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

#include "prerequisites.h"

class QNetworkReply;

///////////////////////////////////////////////////////////////////////////////
/// \brief Asks GitHub for the latest published version of the program.
///
/// Nothing is requested automatically: start() is called only if the user
/// selects "Check for updates" in the help menu. No data about the user or
/// the piano is transmitted. Exactly one of the signals is emitted for each
/// call of start().
///////////////////////////////////////////////////////////////////////////////

class VersionCheck : public QObject
{
    Q_OBJECT
public:
    explicit VersionCheck(QObject *parent = nullptr);

    /// Send the request. Ignored while the previous one is still running.
    void start();

    /// \brief Extract the version from the answer of the server
    /// \param json : Description of the latest release (GitHub REST API)
    /// \return Version without the leading "v", empty if there is none
    static QString parseVersion(const QByteArray &json);

    /// \brief Compare two versions numerically, so that 2.10.0 > 2.9.0
    static bool isNewer(const QString &version, const QString &installed);

signals:
    void updateAvailable(const QString &version);   ///< There is a newer version
    void upToDate();                                ///< The program is up to date
    void failed();                                  ///< No usable answer

private:
    void onFinished(QNetworkReply *reply);

    QNetworkAccessManager mNetwork;
    bool mRunning = false;
};

#endif // VERSIONCHECK_H
