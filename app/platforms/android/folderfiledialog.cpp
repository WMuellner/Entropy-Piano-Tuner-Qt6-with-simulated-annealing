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

#include "folderfiledialog.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJniEnvironment>
#include <QJniObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QScroller>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "core/system/log.h"
#include "qtconfig.h"

namespace {

const int ADDRESS_ROLE = Qt::UserRole;

/// Texts which already exist in the translations
QString existingText(const char *text)
{
    return QCoreApplication::translate("SimpleFileDialog", text);
}

QJniObject application()
{
    return QJniObject::callStaticObjectMethod("org/uniwue/tp3/TunerApplication", "getInstance",
                                              "()Lorg/uniwue/tp3/TunerApplication;");
}

QString callWithText(const char *method, const QString &argument)
{
    const QJniObject text = QJniObject::fromString(argument);
    const QJniObject result = application().callObjectMethod(
                method, "(Ljava/lang/String;)Ljava/lang/String;", text.object<jstring>());
    return result.isValid() ? result.toString() : QString();
}

}   // namespace

QString FolderFileDialog::getOpenFile(QWidget *parent, const QString &title)
{
    FolderFileDialog dialog(parent, title, false, QString(), ".ept");
    return dialog.exec() == QDialog::Accepted ? dialog.mResult : QString();
}

QString FolderFileDialog::getSaveFile(QWidget *parent, const QString &title,
                                      const QString &name, const QString &ending)
{
    FolderFileDialog dialog(parent, title, true, name, ending);
    return dialog.exec() == QDialog::Accepted ? dialog.mResult : QString();
}

FolderFileDialog::FolderFileDialog(QWidget *parent, const QString &title, bool save,
                                   const QString &name, const QString &ending) :
    QDialog(parent, Qt::Window),
    mSave(save),
    mEnding(ending)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(9, 4, 9, 4);

    QHBoxLayout *header = new QHBoxLayout;
    layout->addLayout(header);
    header->addWidget(new QLabel("<h2>" + title.toHtmlEscaped() + "</h2>"));
    mFolderLabel = new QLabel;
    mFolderLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    header->addWidget(mFolderLabel, 1);

    // The name is above the list, because the keyboard covers the lower half
    mNameEdit = new QLineEdit(name);
    if (mSave) {
        QHBoxLayout *nameLayout = new QHBoxLayout;
        layout->addLayout(nameLayout);
        nameLayout->addWidget(new QLabel(existingText("Name:")));
        nameLayout->addWidget(mNameEdit);
    } else {
        mNameEdit->setParent(this);
        mNameEdit->hide();
    }

    mHint = new QLabel(tr("Android has to allow once that the application uses a folder "
                          "for the piano files. Press \"%1\" and confirm the suggested folder "
                          "\"EntropyTuner\". Then the files are listed here.")
                       .arg(tr("Choose folder...")));
    mHint->setWordWrap(true);
    mHint->setAlignment(Qt::AlignCenter);
    layout->addWidget(mHint, 1);

    mList = new QTreeWidget;
    mList->setColumnCount(2);
    mList->setRootIsDecorated(false);
    mList->header()->hide();
    mList->header()->setStretchLastSection(false);
    mList->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    mList->header()->setSectionResizeMode(1, QHeaderView::Fixed);
    mList->header()->resizeSection(1, mList->fontMetrics().height() * 5 / 2);
    mList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    layout->addWidget(mList, 1);
    QScroller::grabGesture(mList->viewport(), QScroller::LeftMouseButtonGesture);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    layout->addLayout(buttonLayout);
    QPushButton *folderButton = new QPushButton(tr("Choose folder..."));
    QPushButton *otherButton = new QPushButton(tr("Other place..."));
    buttonLayout->addWidget(folderButton);
    buttonLayout->addWidget(otherButton);
    QDialogButtonBox *buttons = new QDialogButtonBox(
                QDialogButtonBox::Cancel | (mSave ? QDialogButtonBox::Save : QDialogButtonBox::Open));
    mAcceptButton = buttons->button(mSave ? QDialogButtonBox::Save : QDialogButtonBox::Open);
    buttonLayout->addWidget(buttons, 1);
    for (QPushButton *button : {folderButton, otherButton}) button->setAutoDefault(false);

    connect(folderButton, &QPushButton::clicked, this, &FolderFileDialog::chooseFolder);
    connect(otherButton, &QPushButton::clicked, this, &FolderFileDialog::chooseOtherPlace);
    connect(buttons, &QDialogButtonBox::accepted, this, &FolderFileDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &FolderFileDialog::reject);
    connect(mList, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        if (mSave) mNameEdit->setText(item->text(0));
    });
    connect(mList, &QTreeWidget::itemDoubleClicked, this, &FolderFileDialog::accept);

    readFolder();
    SHOW_DIALOG(this);
}

void FolderFileDialog::readFolder()
{
    // name of the folder, then name and address of each file
    const QString answer = callWithText("listFiles", mEnding);
    const QStringList lines = answer.split('\n');
    const bool valid = !answer.isEmpty();

    mFolderLabel->setText(lines.first());
    mHint->setVisible(!valid);
    mList->setVisible(valid);
    mList->clear();
    QList<QTreeWidgetItem*> items;
    const int textHeight = mList->fontMetrics().height();
    for (int i = 1; i + 1 < lines.size(); i += 2) {
        QTreeWidgetItem *item = new QTreeWidgetItem(QStringList(lines[i].chopped(mEnding.size())));
        item->setData(0, ADDRESS_ROLE, lines[i + 1]);
        item->setSizeHint(0, QSize(0, textHeight * 2));
        items.append(item);
    }
    std::sort(items.begin(), items.end(), [](QTreeWidgetItem *a, QTreeWidgetItem *b) {
        return QString::localeAwareCompare(a->text(0), b->text(0)) < 0;
    });
    mList->addTopLevelItems(items);
    for (QTreeWidgetItem *item : items) {
        QToolButton *button = new QToolButton;
        button->setAutoRaise(true);
        button->setIcon(QIcon(":/media/icons/edit-delete.png"));
        button->setIconSize(QSize(textHeight, textHeight) * 1.7);
        connect(button, &QToolButton::clicked, this, &FolderFileDialog::deleteFile);
        mList->setItemWidget(item, 1, button);
    }

    // For opening, one file is always selected
    if (!mSave && !items.isEmpty()) mList->setCurrentItem(items.first());
    mAcceptButton->setEnabled(valid && (mSave || !items.isEmpty()));
}

QString FolderFileDialog::fileName() const
{
    QString name = mNameEdit->text().trimmed();
    if (name.endsWith(mEnding, Qt::CaseInsensitive)) name.chop(mEnding.size());
    name.replace(QRegularExpression("[\\\\/:*?\"<>|\\x00-\\x1f]"), "_");
    return name.isEmpty() ? QString() : name + mEnding;
}

QTreeWidgetItem *FolderFileDialog::findFile(const QString &fileName) const
{
    // The storage of Android does not distinguish between upper and lower case
    for (int i = 0; i < mList->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = mList->topLevelItem(i);
        if ((item->text(0) + mEnding).compare(fileName, Qt::CaseInsensitive) == 0) return item;
    }
    return nullptr;
}

void FolderFileDialog::accept()
{
    if (!mAcceptButton->isEnabled()) return;

    if (!mSave) {
        if (!mList->currentItem()) return;
        mResult = mList->currentItem()->data(0, ADDRESS_ROLE).toString();
        QDialog::accept();
        return;
    }

    const QString name = fileName();
    if (name.isEmpty()) {
        QMessageBox::information(this, existingText("Invalid filename"),
                                 existingText("Please provide a valid filename."));
        return;
    }
    if (QTreeWidgetItem *item = findFile(name)) {
        if (QMessageBox::warning(this, existingText("File existing"),
                                 existingText("A file with the given name already exists at %1. "
                                              "Do you want to overwrite it?")
                                 .arg(mFolderLabel->text() + "/" + name),
                                 QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
        mResult = item->data(0, ADDRESS_ROLE).toString();
    } else {
        mResult = callWithText("createFile", name);
        if (mResult.isEmpty()) {
            QMessageBox::critical(this, QCoreApplication::translate("MainWindow", "Error"),
                                  QCoreApplication::translate("MainWindow", "File could not be saved."));
            return;
        }
    }
    QDialog::accept();
}

void FolderFileDialog::chooseFolder()
{
    // The Java part keeps the permission and remembers the folder
    if (!QFileDialog::getExistingDirectory(this).isEmpty()) readFolder();
}

void FolderFileDialog::chooseOtherPlace()
{
    // Android does not know ept files, therefore there is no filter
    const QString file = mSave ? QFileDialog::getSaveFileName(this, QString(), fileName())
                               : QFileDialog::getOpenFileName(this);
    if (file.isEmpty()) return;
    mResult = file;
    QDialog::accept();
}

void FolderFileDialog::deleteFile()
{
    for (int i = 0; i < mList->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = mList->topLevelItem(i);
        if (mList->itemWidget(item, 1) != sender()) continue;

        if (QMessageBox::question(this, existingText("Remove file"),
                                  existingText("Are you sure that you really want to delete the file \"%1\"?")
                                  .arg(item->text(0)),
                                  QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes) return;

        const QJniObject address = QJniObject::fromString(item->data(0, ADDRESS_ROLE).toString());
        if (!application().callMethod<jboolean>("deleteFile", "(Ljava/lang/String;)Z",
                                                address.object<jstring>())) {
            LogW("A file could not be deleted.");
        }
        // The button belongs to the list, so do not delete it within its own signal
        QMetaObject::invokeMethod(this, &FolderFileDialog::readFolder, Qt::QueuedConnection);
        return;
    }
}
