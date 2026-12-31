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

#include "numberpad.h"

#include <QApplication>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

const QChar BACKSPACE(0x232B);

/// Year fields are QDateTimeEdits that show nothing but the year
bool isYear(const QAbstractSpinBox *box)
{
    const auto *edit = qobject_cast<const QDateTimeEdit*>(box);
    return edit && edit->displayFormat() == QLatin1String("yyyy");
}

bool isNumber(const QAbstractSpinBox *box)
{
    return qobject_cast<const QSpinBox*>(box) || qobject_cast<const QDoubleSpinBox*>(box) ||
            isYear(box);
}

/// Number without superfluous zeros
QString numberText(double value, int decimals)
{
    QString text = QString::number(value, 'f', decimals);
    if (decimals > 0)
    {
        while (text.endsWith('0')) text.chop(1);
        if (text.endsWith('.')) text.chop(1);
    }
    return text;
}

}   // namespace

/// Opens the keypad if a spin box is tapped
class NumberPadFilter : public QObject
{
public:
    NumberPadFilter(std::function<void(QAbstractSpinBox*)> open)
        : QObject(qApp), mOpen(std::move(open)) {}

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        const bool show = event->type() == QEvent::Show;
        if (!show && event->type() != QEvent::MouseButtonRelease) return false;

        auto *edit = qobject_cast<QLineEdit*>(object);
        auto *box = edit ? qobject_cast<QAbstractSpinBox*>(edit->parentWidget()) : nullptr;
        if (!box || !isNumber(box) || box->isReadOnly() || !box->isEnabled()) return false;

        if (show)
        {
            // otherwise the on-screen keyboard would also appear
            edit->setReadOnly(true);
            return false;
        }
        // After scrolling the button is released outside of the field
        if (edit->rect().contains(static_cast<QMouseEvent*>(event)->position().toPoint()))
        {
            QPointer<QAbstractSpinBox> target(box);
            QMetaObject::invokeMethod(this, [this, target] { if (target) mOpen(target); },
                                      Qt::QueuedConnection);
        }
        return false;
    }

private:
    std::function<void(QAbstractSpinBox*)> mOpen;
};

void NumberPad::install()
{
    qApp->installEventFilter(new NumberPadFilter([] (QAbstractSpinBox *box) {
        NumberPad *pad = new NumberPad(box);
        pad->setAttribute(Qt::WA_DeleteOnClose);
        pad->open();
    }));
}

NumberPad::NumberPad(QAbstractSpinBox *spinBox)
    : QDialog(spinBox->window()), mSpinBox(spinBox)
{
    // the dialog of the spin box may be closed by the system
    connect(spinBox, &QObject::destroyed, this, [this] { mSpinBox = nullptr; reject(); });

    double value = 0;
    if (const auto *box = qobject_cast<QDoubleSpinBox*>(spinBox))
    {
        mDecimals = box->decimals();
        mMinimum = box->minimum();
        mMaximum = box->maximum();
        value = box->value();
    }
    else if (const auto *box = qobject_cast<QSpinBox*>(spinBox))
    {
        mMinimum = box->minimum();
        mMaximum = box->maximum();
        value = box->value();
    }
    else if (const auto *edit = qobject_cast<QDateTimeEdit*>(spinBox))
    {
        mMinimum = edit->minimumDate().year();
        mMaximum = std::min(edit->maximumDate().year(), 9999);
        value = edit->date().year();
    }
    mText = numberText(value, mDecimals);

    // visible border, the dialog has no title bar on the phone
    setObjectName("NumberPad");
    setStyleSheet("#NumberPad { border: 2px solid gray; }");

    QGridLayout *layout = new QGridLayout(this);
    layout->setSpacing(6);

    mDisplay = new QLabel;
    mDisplay->setAlignment(Qt::AlignCenter);
    layout->addWidget(mDisplay, 0, 0, 1, 4);

    QLabel *limits = new QLabel(QString("%1 %2 %3").arg(
            locale().toString(mMinimum, 'f', mDecimals), QString(QChar(0x2013)),
            locale().toString(mMaximum, 'f', mDecimals)));
    limits->setAlignment(Qt::AlignCenter);
    layout->addWidget(limits, 1, 0, 1, 4);

    // The keys are placed as on a telephone. The free place in the last row is
    // used for the decimal point or the sign.
    const QString rows[] = {"123", "456", "789"};
    auto addKey = [&] (QChar key, int row, int column) {
        QPushButton *button = new QPushButton;
        if (key == BACKSPACE) button->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
        else button->setText(key == '.' ? locale().decimalPoint() : QString(key));
        QFont font = button->font();
        font.setPixelSize(20);
        button->setFont(font);
        button->setMinimumSize(64, 40);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, key] { press(key); });
        layout->addWidget(button, row, column);
    };
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column) addKey(rows[row][column], row + 2, column);
    if (mDecimals > 0) addKey('.', 5, 0);
    addKey('0', 5, 1);
    addKey(BACKSPACE, 5, 2);
    if (mMinimum < 0) addKey('-', 2, 3);

    QDialogButtonBox *buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Vertical);
    mOkButton = buttons->button(QDialogButtonBox::Ok);
    for (QAbstractButton *button : buttons->buttons()) button->setMinimumHeight(40);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { applyToSpinBox(); accept(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons, 3, 3, 3, 1);

    updateDisplay();
}

void NumberPad::press(QChar key)
{
    if (key == BACKSPACE)
    {
        mText.chop(1);
        mReplace = false;
    }
    else if (key == '-')
    {
        if (mText.startsWith('-')) mText.remove(0, 1);
        else mText.prepend('-');
        mReplace = false;
    }
    else
    {
        if (mReplace) mText.clear();
        mReplace = false;
        const int point = mText.indexOf('.');
        if (key == '.')
        {
            if (point < 0) mText += mText.isEmpty() ? QString("0.") : QString(key);
        }
        else if (mText.size() < 9 && (point < 0 || mText.size() - point <= mDecimals))
        {
            mText += key;
        }
    }
    updateDisplay();
}

void NumberPad::updateDisplay()
{
    QString text = mText;
    text.replace('.', locale().decimalPoint());
    QFont font = mDisplay->font();
    font.setPixelSize(26);
    mDisplay->setFont(font);
    mDisplay->setText(text);

    // gray: old number, red: outside of the limits
    const bool valid = isValid();
    mDisplay->setStyleSheet(QString("background: white; border: 1px solid gray; color: %1;")
                            .arg(mReplace ? "gray" : valid ? "black" : "red"));
    mOkButton->setEnabled(valid);
}

bool NumberPad::isValid(double *value) const
{
    bool ok = false;
    const double number = mText.toDouble(&ok);
    if (value) *value = number;
    const double tolerance = 1e-9;
    return ok && number >= mMinimum - tolerance && number <= mMaximum + tolerance;
}

void NumberPad::applyToSpinBox()
{
    double value = 0;
    if (!mSpinBox || !isValid(&value)) return;

    if (auto *box = qobject_cast<QDoubleSpinBox*>(mSpinBox))
        box->setValue(value);
    else if (auto *box = qobject_cast<QSpinBox*>(mSpinBox))
        box->setValue(static_cast<int>(std::lround(value)));
    else if (auto *edit = qobject_cast<QDateTimeEdit*>(mSpinBox))
        edit->setDate(QDate(static_cast<int>(std::lround(value)), 1, 1));
    emit mSpinBox->editingFinished();
}
