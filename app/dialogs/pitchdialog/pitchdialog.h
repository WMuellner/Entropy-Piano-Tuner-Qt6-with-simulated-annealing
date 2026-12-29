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

#ifndef PITCHDIALOG_H
#define PITCHDIALOG_H

#include <QDialog>

#include "core/messages/messagelistener.h"
#include "core/piano/piano.h"

class QButtonGroup;
class QDialogButtonBox;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QRadioButton;

///////////////////////////////////////////////////////////////////////////////
/// \brief Dialog for pianos that are far out of tune
///
/// The dialog first asks the user to strike A4 and waits for the result of the
/// measurement (MessagePitchMeasurement, sent by the SignalAnalyzer). Then it
/// shows where the piano is, and the user selects the frequency to which A4
/// shall be tuned and how to go on. The dialog changes nothing itself; if it
/// is accepted, the main window reads the selection and applies it.
///////////////////////////////////////////////////////////////////////////////

class PitchDialog : public QDialog, public MessageListener {
  Q_OBJECT

public:
  explicit PitchDialog(const Piano &piano, QWidget *parent);
  ~PitchDialog() {}

  /// Measured frequency of A4 in Hz
  double getMeasuredPitch() const { return mMeasuredPitch; }
  /// Selected target frequency of A4 in Hz
  double getTargetPitch() const;
  /// True: rough tuning with a typical curve. False: record the keys first
  bool isRoughTuningSelected() const;

protected:
  void handleMessage(MessagePtr m) override final;

private:
  void showSelection(double frequency);
  QRadioButton *addTarget(int row, const QString &text, double frequency,
                          QDoubleSpinBox *spinBox = nullptr);
  void updateOtherValue();
  void updateDescription();

private:
  const Piano &mPiano;       ///< The piano to be tuned
  double mMeasuredPitch = 0; ///< Result of the measurement in Hz

  QLabel *mPromptLabel = nullptr;       ///< Page 1: request to strike A4
  QWidget *mSelectionWidget = nullptr;  ///< Page 2: selection of the target
  QLabel *mPitchLabel = nullptr;        ///< Measured frequency
  QLabel *mDistanceLabel = nullptr;     ///< Distance from the target
  QGridLayout *mTargetLayout = nullptr; ///< Table of the targets
  QButtonGroup *mTargetGroup = nullptr; ///< Id = row in the table
  QVector<double> mTargets;             ///< Frequency by id, 0 = spin box
  QDoubleSpinBox *mOtherValue = nullptr;
  QLabel *mOtherCents = nullptr;   ///< Change of the pitch for the spin box
  QLabel *mOtherTension = nullptr; ///< Change of the tension for the spin box
  QRadioButton *mRoughTuning = nullptr;
  QRadioButton *mRecordKeys = nullptr;
  QDialogButtonBox *mButtons = nullptr;
};

#endif // PITCHDIALOG_H
