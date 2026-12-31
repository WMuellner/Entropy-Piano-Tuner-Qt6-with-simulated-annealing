/*****************************************************************************
 * Copyright 2026 Walter Müllner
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
//             Name of the current file in the tool bar on small screens
//=============================================================================

#ifndef FILENAMELABEL_H
#define FILENAMELABEL_H

#include <QWidget>

///////////////////////////////////////////////////////////////////////////////
/// \brief Shows the name of the current file, replaces the window title
///
/// On Android there is no title bar. The name takes the free space in the tool
/// bar and is written in up to two lines. A star marks unsaved changes.
///////////////////////////////////////////////////////////////////////////////
class FileNameLabel : public QWidget
{
public:
    explicit FileNameLabel(QWidget *parent = nullptr);

    /// \param name : The name to be shown
    /// \param changed : True if there are unsaved changes
    void setFileName(const QString &name, bool changed);

    /// Name of a file. The address of a document (content://...) does not always
    /// contain the name, in this case the system is asked for it.
    static QString nameOfFile(const QString &path);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString mName;
    bool mChanged = false;
};

#endif // FILENAMELABEL_H
