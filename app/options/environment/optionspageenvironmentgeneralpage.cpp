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

#include "optionspageenvironmentgeneralpage.h"

#include <QMessageBox>
#include <QGridLayout>
#include <QLabel>
#include <QGroupBox>
#include <QFormLayout>

#include "dialogs/donotshowagainmessagebox.h"
#include "implementations/settingsforqt.h"

namespace options {

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor for the Environment-General registration card
/// \param optionsDialog : Pointer to the parent options dialog
///////////////////////////////////////////////////////////////////////////////

PageEnvironmentGeneral::PageEnvironmentGeneral (OptionsDialog *optionsDialog)
{
    QGridLayout *inputLayout = new QGridLayout;
    this->setLayout(inputLayout);

    inputLayout->setColumnStretch(1, 1);

    QGroupBox *userInterface = new QGroupBox(tr("User Interface"));
    inputLayout->addWidget(userInterface, 0, 0);

    QFormLayout *userInterfaceLayout = new QFormLayout;
    userInterface->setLayout(userInterfaceLayout);

    mLanguageSelection = new QComboBox;
    userInterfaceLayout->addRow(new QLabel(tr("Language")), mLanguageSelection);

    mLanguageSelection->addItem(tr("<System Language>"), QVariant(""));

    //**********************************************************************
    //
    //  PLEASE ADD A NEW LANGUAGE HERE:
    //
    //  Keep the list sorted by the native name of the language: first the
    //  Latin alphabet from A to Z, then Cyrillic, Chinese and Korean.
    //  The order can be changed safely, because the settings store the
    //  language code ("de") and not the position in the list.
    //
    mLanguageSelection->addItem("Deutsch", QVariant("de"));
    mLanguageSelection->addItem("English", QVariant("en"));
    mLanguageSelection->addItem("Español", QVariant("es"));
    mLanguageSelection->addItem("Français", QVariant("fr"));
    mLanguageSelection->addItem("Italiano", QVariant("it"));
    mLanguageSelection->addItem("Polski", QVariant("pl"));
    mLanguageSelection->addItem("Português", QVariant("pt"));
    mLanguageSelection->addItem("Русский", QVariant("ru"));
    mLanguageSelection->addItem("中文", QVariant("zh"));
    mLanguageSelection->addItem("한국어", QVariant("ko"));

    // Show all languages without a scroll bar (the default limit is 10 entries).
    // If the screen is too small for the list, Qt still limits its height.
    mLanguageSelection->setMaxVisibleItems(mLanguageSelection->count());

    mLanguageSelection->setCurrentIndex(0);

    for (int i = 0; i < mLanguageSelection->count(); i++)
    {
        if (mLanguageSelection->itemData(i).toString().toStdString() == SettingsForQt::getSingleton().getLanguageId()) {
            mLanguageSelection->setCurrentIndex(i);
            break;
        }
    }

	mTuningCurveRangeSelection = new QComboBox;
	userInterfaceLayout->addRow(new QLabel(tr("Tuning curve range")), mTuningCurveRangeSelection);
	mTuningCurveRangeSelection->addItem("±60 Cent", QVariant(60));
	mTuningCurveRangeSelection->addItem("±75 Cent", QVariant(75));
	mTuningCurveRangeSelection->addItem("±100 Cent", QVariant(100));

	int currentRange = SettingsForQt::getSingleton().getTuningCurveRangeInCents();
	int rangeIndex = mTuningCurveRangeSelection->findData(QVariant(currentRange));
	mTuningCurveRangeSelection->setCurrentIndex(rangeIndex >= 0 ? rangeIndex : 1);

    mResetWarningsButton = new QPushButton(tr("Reactivate warnings"));
    userInterfaceLayout->addRow(mResetWarningsButton, (QWidget*)nullptr);
    mResetWarningsButton->setEnabled(SettingsForQt::getSingleton().countActiveDoNotShowAgainMessageBoxes() > 0);

    // notify if changes are made
    QObject::connect(mLanguageSelection, SIGNAL(currentIndexChanged(int)), optionsDialog, SLOT(onChangesMade()));

    // TuningCurveRangeSelection
	QObject::connect(mTuningCurveRangeSelection, SIGNAL(currentIndexChanged(int)), optionsDialog, SLOT(onChangesMade()));

    // buttons
    QObject::connect(mResetWarningsButton, SIGNAL(clicked()), this, SLOT(onReactivateWarnings()));
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Function called when the changes are applied
///
/// This function checks whether the language has been changed. If this was
/// the case, a warning is shown that the new language will be visible only
/// after restarting the application
///////////////////////////////////////////////////////////////////////////////

void PageEnvironmentGeneral::apply()
{
    if (mLanguageSelection->currentData().toString().toStdString() !=
            SettingsForQt::getSingleton().getLanguageId())
    {
        QMessageBox::information(this, tr("Information"),
                                 tr("The language change will take effect after a restart of the entropy piano tuner."));
        SettingsForQt::getSingleton().setLanguageId(mLanguageSelection->currentData().toString().toStdString());
    }

	int selectedRange = mTuningCurveRangeSelection->currentData().toInt();
	if (selectedRange != SettingsForQt::getSingleton().getTuningCurveRangeInCents())
	{
	  SettingsForQt::getSingleton().setTuningCurveRangeInCents(selectedRange);
	}
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Reactivate warnings
///
/// This function reactivates all warnings that have been previously diabled by
/// checking the box "Do not show this again".
///////////////////////////////////////////////////////////////////////////////

void PageEnvironmentGeneral::onReactivateWarnings()
{
    SettingsForQt::getSingleton().clearAllDoNotShowAgainMessageBoxes();
    mResetWarningsButton->setEnabled(false);
}


}  // namespace options
