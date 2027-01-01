# Entropy Tuner on Android

*[Deutsche Fassung](ANDROID.de.md)*

This short guide only describes what is different on the phone compared with the PC. How to record, calculate and tune a piano, what the tuning methods do and what the displays mean is explained in the [manual (PDF)](Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf).

## 1. Requirements and installation

- **Android 9 to 17.** So far the app has been tried on a Samsung Galaxy A52 with Android 14.
- The offered APK file is for devices with a **64-bit ARM processor** (arm64-v8a).
- The app only runs in **landscape** orientation.

To install the app:

1. Download the file `EntropyTuner-Qt6-v…-Android-arm64.apk` from the [Releases](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing/releases) page on the phone, or copy it from the PC to the phone. Then tap the file.
2. As it does not come from an app store, Android asks once whether apps from this source may be installed. This has to be allowed.
3. Start the app *Entropy Tuner*. When it asks for the **microphone**, grant the permission. Without it the app can neither record nor measure while tuning.

From January 2027 on, Google is [gradually introducing](https://developer.android.com/blog/posts/android-developer-verification-2027) a check of the developer registration for all sources of apps. Android may then require additional steps to install apps that are not registered.

The licences of the included components are offered on the Releases page as a separate file, `EntropyTuner-Qt6-v…-Android-Licenses.zip`.

## 2. The screen

| Where | What |
|---|---|
| **Top** | Symbols as on the PC, a floppy disk for *Save*, a floppy disk with a pen for *Save As*. Next to them is the name of the open file with a sign for unsaved changes. The menu (three lines) with *File*, *Tools*, *Help* and *Exit* is at the far right |
| **Left** | Modes *Idle*, *Record*, *Calculate*, *Tune* |
| **Centre** | Level meter with the buttons for microphone and speaker, below it the tuning curve and the keyboard |

The **back key** of Android closes dialogs and menus.

## 3. Opening and saving files

As on the PC, piano files have the extension `.ept` and can be exchanged in both directions. The app shows them in a list of its own.

**Once at the beginning: allow the folder.** Android only gives an app access to a folder after it has been confirmed once.

1. Tap *Open*, then **Choose folder...**
2. Android suggests the folder **EntropyTuner** within the folder *Documents*. Confirm this folder.
3. The files of this folder are then listed. The permission is kept until the app is uninstalled.

**Copying files from the PC to the phone:** connect the phone with the USB cable, allow file transfer on the phone and copy the `.ept` files into the folder **Documents/EntropyTuner**.

| What | How |
|---|---|
| **Open** | Tap the file, then *Open*. A double tap works as well |
| **Save** | For an existing file the app asks whether it should be overwritten. For a new piano it asks for the name |
| **Save As** | Enter a name, or tap an existing file to use its name |
| **Delete** | Tap the symbol to the right of the file and confirm the question |
| **Other place...** | Opens the file picker of Android, for example for files in *Downloads* |

Opening and saving large files takes a moment. While saving, *Saving file...* is shown, followed by *File saved* for a short time.

## 4. Selecting a key

On the small keyboard the keys are too narrow for a finger. Tapping it therefore opens a **large view** with about ten labelled keys.

| Movement | Effect |
|---|---|
| Swipe | Move the visible range |
| Tap once | Select the key |
| Tap the same key again | Fix the key (dark red) in case the program recognises it wrongly |
| Tap a third time | Remove the selection |
| X | Close the large view |

As on the PC, a red cross on a key means that it has not been recorded yet. If all keys are recorded in order, the selection moves along by itself and the large view is not needed.

## 5. Entering numbers

Tapping a number field, for example the concert pitch in the piano data sheet, opens a **number pad**. The first digit replaces the old number. The permitted range is shown below the input field. *OK* accepts the number.

## 6. Recording

- The **microphone button** below the level meter switches the microphone off and on. Crossed out means off; the level meter then shows *Microphone off*. A running recording is discarded.
- Place the phone so that its microphone is not covered, as close to the strings as possible.
- The built-in microphone is sufficient for trying things out. Section 8.6 of the manual explains why a measurement microphone is better.
- Order of the keys, duration of a recording and the red messages: section 8.2 of the manual.

## 7. Calculating

The calculation works as on the PC. Two things are different:

- During the calculation the tuning curve is redrawn every two seconds at most, because drawing takes a lot of time on the phone. The result does not depend on this.
- **Info** opens the algorithm dialog over the whole screen. As long as it is open, the curve is not drawn, while the values in the dialog continue to be updated.

At the end a message shows the figures for *Calculated* and *Recording* side by side. Section 7 of the manual explains what they mean.

## 8. Tuning

While tuning, the phone shows **no tuning curve**, so that the indicator is large enough. Instead there are two switches at the left:

| Switch | Display |
|---|---|
| **Spectrum** | Position of the sound relative to the target, 50 cents to each side |
| **Stroboscope** | Moving strips. If they stand still, the pitch is right |

Both can be used together, or only one of them. One always stays on. Key, arrow and deviation in cents and Hz are always visible. Section 8.4 of the manual explains how to read the displays.

## 9. What has not been checked yet

- Tuning a whole piano with the phone
- Passing on files with *Share*
- Keyboards and devices connected by USB MIDI
- Phones and tablets other than the Galaxy A52, versions other than Android 14

## Licence

The Entropy Tuner is licensed under the **GNU General Public License, version 3 or later**, without any warranty. The [source code](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing) is freely available. Origin and authors are given in the [README](../README.md#origin-and-licence).

Piano tuning requires practice, and mistakes can damage strings and instrument. Use at your own risk.
