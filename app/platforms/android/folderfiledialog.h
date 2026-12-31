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

#ifndef FOLDERFILEDIALOG_H
#define FOLDERFILEDIALOG_H

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

///////////////////////////////////////////////////////////////////////////////
/// \brief Simple list of the piano files in one folder
///
/// The user chooses the folder once in the dialog of Android. From then on the
/// files are shown in a plain list, where they can be opened, overwritten and
/// deleted. The dialog of Android is still available for all other places.
///////////////////////////////////////////////////////////////////////////////

class FolderFileDialog : public QDialog
{
    Q_OBJECT

public:
    /// \brief Ask for an existing file
    /// \return content address, empty if canceled
    static QString getOpenFile(QWidget *parent, const QString &title);

    /// \brief Ask for a file to be written
    /// \param name : Suggested name without ending
    /// \param ending : File ending with dot
    /// \return content address, empty if canceled
    static QString getSaveFile(QWidget *parent, const QString &title,
                               const QString &name, const QString &ending);

public slots:
    void accept() override;

private slots:
    void chooseFolder();
    void chooseOtherPlace();
    void deleteFile();

private:
    FolderFileDialog(QWidget *parent, const QString &title, bool save,
                     const QString &name, const QString &ending);

    void readFolder();              ///< Fill the list with the files of the folder
    QString fileName() const;       ///< Entered name with ending, empty if invalid
    QTreeWidgetItem *findFile(const QString &fileName) const;

    const bool mSave;               ///< Save or open
    const QString mEnding;
    QString mResult;                ///< Address of the selected file
    QLabel *mFolderLabel;
    QLabel *mHint;                  ///< Shown as long as there is no folder
    QTreeWidget *mList;
    QLineEdit *mNameEdit;
    QPushButton *mAcceptButton;
};

#endif // FOLDERFILEDIALOG_H
