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

#include "versioncheck.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QVersionNumber>

#include "core/system/log.h"
#include "core/system/serverinfo.h"
#include "core/system/version.h"

VersionCheck::VersionCheck(QObject *parent)
    : QObject(parent)
{
}

void VersionCheck::start()
{
    if (mRunning) return;
    mRunning = true;

    QNetworkRequest request(QUrl(QString::fromStdString(serverinfo::LATEST_RELEASE_API_ADDRESS)));
    // GitHub rejects requests without a user agent
    request.setHeader(QNetworkRequest::UserAgentHeader, "EntropyTuner/" EPT_VERSION_STRING);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(10000);      // milliseconds

    QNetworkReply *reply = mNetwork.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { onFinished(reply); });
}

void VersionCheck::onFinished(QNetworkReply *reply)
{
    mRunning = false;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError)
    {
        LogW("Check for updates failed: %s", reply->errorString().toStdString().c_str());
        emit failed();
        return;
    }

    const QString version = parseVersion(reply->readAll());
    if (version.isEmpty())
    {
        LogW("Check for updates failed: no version in the answer of the server");
        emit failed();
    }
    else if (isNewer(version, EPT_VERSION_STRING)) emit updateAvailable(version);
    else emit upToDate();
}

QString VersionCheck::parseVersion(const QByteArray &json)
{
    // The tags of the releases are named "v2.5.0"
    QString tag = QJsonDocument::fromJson(json).object().value("tag_name").toString();
    if (tag.startsWith('v')) tag.remove(0, 1);
    return QVersionNumber::fromString(tag).isNull() ? QString() : tag;
}

bool VersionCheck::isNewer(const QString &version, const QString &installed)
{
    return QVersionNumber::fromString(version) > QVersionNumber::fromString(installed);
}
