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

#include "logviewer.h"

#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScroller>
#include <QTextCursor>
#include <QVBoxLayout>

#include "implementations/logfile.h"
#include "qtconfig.h"

LogViewer::LogViewer(LogType type, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Log"));

    QVBoxLayout *mainLayout = new QVBoxLayout;
    setLayout(mainLayout);

    mLogSelection = new QComboBox;
    mLogSelection->addItem(tr("Current log"), CURRENT_LOG);
    mLogSelection->addItem(tr("Previous log"), PREVIOUS_LOG);
    mLogSelection->setCurrentIndex(mLogSelection->findData(type));
    mainLayout->addWidget(mLogSelection);

    mText = new QPlainTextEdit;
    mText->setReadOnly(true);
    mText->setLineWrapMode(QPlainTextEdit::NoWrap);
    mText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    mainLayout->addWidget(mText);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QPushButton *copyButton = buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
    copyButton->setToolTip(tr("Copy the contents of the log to the clipboard."));
    mainLayout->addWidget(buttons);

    QObject::connect(mLogSelection, SIGNAL(currentIndexChanged(int)), this, SLOT(showSelectedLog()));
    QObject::connect(copyButton, SIGNAL(clicked()), this, SLOT(copyToClipboard()));
    QObject::connect(buttons, SIGNAL(rejected()), this, SLOT(reject()));

#ifdef Q_OS_MOBILE
    // scrolling by touch
    QScroller::grabGesture(mText->viewport(), QScroller::LeftMouseButtonGesture);
#endif

    if (parent) resize(parent->size() * 0.7);
    showSelectedLog();

    SHOW_DIALOG(this);
}

void LogViewer::showSelectedLog()
{
    const bool previous = mLogSelection->currentData().toInt() == PREVIOUS_LOG;
    QFile file(previous ? LogFile::previousPath() : LogFile::currentPath());
    if (!file.open(QFile::ReadOnly | QFile::Text))
    {
        mText->setPlainText(tr("Log file does not exist."));
        return;
    }

    mText->setPlainText(QString::fromUtf8(file.readAll()));
    mText->moveCursor(QTextCursor::End);   // the latest messages are at the end
    mText->moveCursor(QTextCursor::StartOfLine);
}

void LogViewer::copyToClipboard()
{
    QGuiApplication::clipboard()->setText(mText->toPlainText());
}
