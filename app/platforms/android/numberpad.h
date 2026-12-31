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
//                    Keypad for numbers on a touch screen
//=============================================================================

#ifndef NUMBERPAD_H
#define NUMBERPAD_H

#include <QDialog>

class QAbstractSpinBox;
class QLabel;
class QPushButton;

///////////////////////////////////////////////////////////////////////////////
/// \brief Keypad for entering a number on a touch screen
///
/// Editing single digits of a spin box is tedious with the on-screen keyboard.
/// Therefore tapping on a spin box opens this keypad. The first digit replaces
/// the old number, and the limits of the number are shown.
///////////////////////////////////////////////////////////////////////////////
class NumberPad : public QDialog
{
public:
    /// Use the keypad for all spin boxes of the application
    static void install();

private:
    NumberPad(QAbstractSpinBox *spinBox);

    void press(QChar key);
    void updateDisplay();
    /// \returns if the text is a number within the limits
    bool isValid(double *value = nullptr) const;
    void applyToSpinBox();

    QAbstractSpinBox *mSpinBox;
    QLabel *mDisplay;
    QPushButton *mOkButton;
    QString mText;              ///< Number with a decimal point
    bool mReplace = true;       ///< The next digit replaces the old number
    int mDecimals = 0;
    double mMinimum = 0;
    double mMaximum = 0;
};

#endif // NUMBERPAD_H
