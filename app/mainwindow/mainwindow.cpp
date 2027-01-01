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

#include "mainwindow.h"
#include "../core/analyzers/recordingrating.h"
#include "../core/messages/message.h"
#include "../core/messages/messagecaluclationprogress.h"
#include "../core/messages/messagefinalkey.h"
#include "../core/messages/messagehandler.h"
#include "../core/messages/messagekeyselectionchanged.h"
#include "../core/messages/messagemodechanged.h"
#include "../core/messages/messagenewfftcalculated.h"
#include "../core/messages/messagepitchmeasurement.h"
#include "../core/messages/messageprojectfile.h"
#include "../core/messages/messagerecorderenergychanged.h"
#include "../core/messages/messagesignalanalysis.h"
#include "../core/system/serverinfo.h"
#include "../core/system/version.h"
#include "recordinghint.h"
#include "ui_mainwindow.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QResource>
#include <QLabel>
#include <QScopeGuard>
#include <QScreen>
#include <QScroller>
#include <QShortcut>
#include <QStatusBar>
#include <QTextBrowser>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QWhatsThis>
#include <algorithm>
#ifndef QT_NO_PROCESS
#include <QProcess>
#endif
#include <QRegularExpression>

#include "dialogs/aboutdialog.h"
#include "dialogs/autoclosingmessagebox.h"
#include "dialogs/donotshowagainmessagebox.h"
#include "dialogs/editpianosheet/editpianosheetdialog.h"
#include "dialogs/log/logviewer.h"
#include "dialogs/pitchdialog/pitchdialog.h"
#include "dialogs/plotsdialog/plotsdialog.h"
#include "implementations/settingsforqt.h"
#include "options/optionsdialog.h"

#include "displaysize.h"
#include "qtconfig.h"
#ifdef Q_OS_ANDROID
#include "platforms/android/filenamelabel.h"
#include "platforms/android/touchkeyboard.h"
#endif

const int MAX_NUMBER_OF_INVALID_RECORDINGS_BEFORE_USER_INFORMATION = 3;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      mIconPostfix((QApplication::primaryScreen()->devicePixelRatio() > 1.5)
                       ? "@2x"
                       : ""),
      mCore(nullptr), ui(new Ui::MainWindow) {
  ui->setupUi(this);
  mGraphHeights << 200 << 200;
  mTuningHeights << 200 << 360;
  ui->graphSplitter->setSizes(mGraphHeights);

  // this is in mm
  qreal maxDisplaySize =
      std::max(QGuiApplication::primaryScreen()->physicalSize().width(),
               QGuiApplication::primaryScreen()->physicalSize().height());
  new DisplaySizeDefines(
      maxDisplaySize * 0.0393701,
      ui->modeToolBar->fontMetrics().height()); // convert mm to inch
  // switch for testing a display size
  // new DisplaySizeDefines(DS_XSMALL);

  mVolumeControlGroup = new VolumeControlGroupBox(this);
  ui->controlLayout->addWidget(mVolumeControlGroup, 1);
  QObject::connect(this, SIGNAL(modeChanged(OperationMode)),
                   mVolumeControlGroup, SLOT(onModeChanged(OperationMode)));
  QObject::connect(mVolumeControlGroup, SIGNAL(refreshInputLevels()), this,
                   SLOT(onResetNoiseLevel()));
  QObject::connect(mVolumeControlGroup, SIGNAL(muteMicroToggled(bool)), this,
                   SLOT(onToggleMicroMute(bool)));
  QObject::connect(mVolumeControlGroup, SIGNAL(muteSpeakerToggled(bool)), this,
                   SLOT(onToggleSpeakerMute(bool)));

  mSignalAnalyzerGroup = new SignalAnalyzerGroupBox(this);
  ui->controlLayout->addWidget(mSignalAnalyzerGroup, 0);
  QObject::connect(this, SIGNAL(modeChanged(OperationMode)),
                   mSignalAnalyzerGroup, SLOT(onModeChanged(OperationMode)));

  // The large tuning indicator takes the place of the spectrum during tuning
  mTuningIndicatorGroup = new TuningIndicatorGroupBox(this);
  mTuningIndicatorGroup->setVisible(false);
  ui->graphSplitter->addWidget(mTuningIndicatorGroup);

  mKeyboardGraphicsView = new KeyboardGraphicsView(this);
  qobject_cast<QBoxLayout *>(ui->centralWidget->layout())
      ->addWidget(mKeyboardGraphicsView);

  // Tool bars
  int iconSize = ui->modeToolBar->fontMetrics().height();
  QSize modeIconSize = QSize(iconSize, iconSize) * 2;
  ui->modeToolBar->setObjectName("modeToolBar");
  ui->modeToolBar->setIconSize(QSize(iconSize, iconSize) * 2);

  QScrollArea *modeScrollArea = new QScrollArea;
  ui->modeToolBar->addWidget(modeScrollArea);
  ui->modeToolBar->setContextMenuPolicy(Qt::PreventContextMenu);
  modeScrollArea->setWidgetResizable(true);
  modeScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  modeScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  modeScrollArea->setStyleSheet("\
                        QScrollArea { background: transparent; } \
                        QScrollArea > QWidget > QWidget { background: transparent; } \
                        ");
  modeScrollArea->setFrameShape(QFrame::NoFrame);
  QScroller::grabGesture(modeScrollArea->viewport(),
                         QScroller::LeftMouseButtonGesture);
  QWidget *modeScrollContents = new QWidget;
  modeScrollArea->setWidget(modeScrollContents);
  modeScrollContents->setSizePolicy(QSizePolicy::Preferred,
                                    QSizePolicy::Preferred);
  QVBoxLayout *modeScrollLayout = new QVBoxLayout;
  modeScrollLayout->setContentsMargins(0, 0, 0, 0);
  modeScrollLayout->setSpacing(0);
  modeScrollContents->setLayout(modeScrollLayout);

  QButtonGroup *group = new QButtonGroup(this);

  auto createModeToolButton = [this, modeIconSize, group, modeScrollLayout]() {
    QToolButton *b = new QToolButton(this);
    group->addButton(b);
    b->setAutoRaise(true);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setCheckable(true);
    b->setIconSize(modeIconSize);
    b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    modeScrollLayout->addWidget(b);
    return b;
  };

  QToolButton *idleButton = createModeToolButton();
  idleButton->setText(tr("Idle"));
  idleButton->setIcon(QIcon(":/media/icons/system-idle.png"));
  idleButton->setWhatsThis(tr("Press this button to switch to the idle mode."));
  connect(idleButton, SIGNAL(toggled(bool)), this, SLOT(onModeIdle(bool)));

  QToolButton *recordingButton = createModeToolButton();
  recordingButton->setText(tr("Record"));
  recordingButton->setIcon(
      QIcon::fromTheme("audio-input-microphone",
                       QIcon(":/media/icons/audio-input-microphone.png")));
  recordingButton->setWhatsThis(
      tr("Press this button to switch to the recording mode."));
  connect(recordingButton, SIGNAL(toggled(bool)), this,
          SLOT(onModeRecord(bool)));

  QToolButton *calculatingButton = createModeToolButton();
  calculatingButton->setText(tr("Calculate"));
  calculatingButton->setIcon(QIcon(":/media/icons/note.png"));
  calculatingButton->setWhatsThis(
      tr("Press this button to switch to the calculation mode."));
  connect(calculatingButton, SIGNAL(toggled(bool)), this,
          SLOT(onModeCalculate(bool)));

  QToolButton *tuningButton = createModeToolButton();
  tuningButton->setText(tr("Tune"));
  tuningButton->setIcon(QIcon(":/media/icons/wrest.png"));
  tuningButton->setWhatsThis(
      tr("Press this button to switch to the tuning mode."));
  connect(tuningButton, SIGNAL(toggled(bool)), this, SLOT(onModeTune(bool)));

  idleButton->setChecked(true);

  modeScrollLayout->addStretch();

  // Switches for the graphs, located at the lower end next to the graphs.
  // They are not part of the button group because they do not change the mode.
  auto createViewToolButton = [this, modeIconSize, modeScrollLayout](
      const QString &text, const QString &icon, const QString &help) {
    QToolButton *b = new QToolButton(this);
    b->setAutoRaise(true);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setCheckable(true);
    b->setIconSize(modeIconSize);
    b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    b->setText(text);
    b->setIcon(QIcon(icon));
    b->setWhatsThis(help);
    // rich text, so that long tool tips are wrapped
    b->setToolTip("<p>" + help.toHtmlEscaped() + "</p>");
    modeScrollLayout->addWidget(b);
    return b;
  };

  mOvertoneButton = createViewToolButton(
      tr("Overtones"), ":/media/icons/overtones.png",
      tr("Show the spectrum starting with the fundamental frequency of the key "
         "at the left, followed by its numbered overtones."));
  connect(mOvertoneButton, &QToolButton::toggled, this, [this](bool checked) {
    ui->fourierSpectrumGraphics->setOvertoneView(checked);
    QSettings().setValue("view/overtoneSpectrum", checked);
  });
  // the keyboard view is the default, the last choice is remembered
  mOvertoneButton->setChecked(
      QSettings().value("view/overtoneSpectrum", false).toBool());

  // The next two buttons replace the overtone button in the tuning mode
  mTuningCurveButton = createViewToolButton(
      tr("Curve"), ":/media/icons/mathematical_plot.png",
      tr("Show or hide the tuning curve during tuning."));
  // small displays do not have enough space for the tuning curve
  mTuningCurveButton->setChecked(
      QSettings().value("view/tuningCurveWhileTuning",
                        DisplaySizeDefines::getSingleton()->getGraphDisplayMode() !=
                            GDM_ONE_VISIBLE).toBool());
  connect(mTuningCurveButton, &QToolButton::toggled, this, [this](bool checked) {
    QSettings().setValue("view/tuningCurveWhileTuning", checked);
    updateGraphs(mCurrentMode);
  });

  mStroboscopeButton = createViewToolButton(
      tr("Stroboscope"), ":/media/icons/stroboscope.png",
      tr("Show or hide the stroboscope. You can also press the space key or "
         "touch the tuning indicator."));
  mStroboscopeButton->setChecked(
      SettingsForQt::getSingleton().isStroboscopeActive());
  mTuningIndicatorGroup->setStroboscopeVisible(mStroboscopeButton->isChecked());
  connect(mStroboscopeButton, &QToolButton::toggled, this, [this](bool checked) {
    SettingsForQt::getSingleton().setStroboscopeMode(checked);
    mTuningIndicatorGroup->setStroboscopeVisible(checked);
  });
  connect(mTuningIndicatorGroup, &TuningIndicatorGroupBox::clicked,
          mStroboscopeButton, &QToolButton::toggle);

#ifdef Q_OS_ANDROID
  // On a phone there is no space for the tuning curve. Instead each of the two
  // displays can be hidden, so that the other one becomes larger.
  mTuningCurveButton->setChecked(false);
  mSpectrumButton = createViewToolButton(
      tr("Spectrum"), ":/media/icons/overtones.png",
      tr("Show or hide the spectral display during tuning."));
  modeScrollLayout->insertWidget(
      modeScrollLayout->indexOf(mStroboscopeButton), mSpectrumButton);
  mSpectrumButton->setChecked(
      QSettings().value("view/spectrumWhileTuning", true).toBool() ||
      !mStroboscopeButton->isChecked());
  mTuningIndicatorGroup->setSpectrumVisible(mSpectrumButton->isChecked());
  mSpectrumButton->setVisible(false);
  connect(mSpectrumButton, &QToolButton::toggled, this, [this](bool checked) {
    // at least one display has to remain visible
    if (!checked && !mStroboscopeButton->isChecked()) {
      mSpectrumButton->setChecked(true);
      return;
    }
    QSettings().setValue("view/spectrumWhileTuning", checked);
    mTuningIndicatorGroup->setSpectrumVisible(checked);
  });
  connect(mStroboscopeButton, &QToolButton::toggled, this, [this](bool checked) {
    if (!checked && !mSpectrumButton->isChecked()) {
      mStroboscopeButton->setChecked(true);
    }
  });
#endif

  // Reserve enough space for the widest text, also in other languages. Hidden
  // buttons are not taken into account by the layout.
  int buttonWidth = 0;
  for (const QToolButton *b : modeScrollContents->findChildren<QToolButton *>()) {
    buttonWidth = std::max(buttonWidth, b->sizeHint().width());
  }
  modeScrollArea->setMinimumWidth(buttonWidth);

  mTuningCurveButton->setVisible(false);
  mStroboscopeButton->setVisible(false);

  mModeToolButtons[MODE_IDLE] = idleButton;
  mModeToolButtons[MODE_RECORDING] = recordingButton;
  mModeToolButtons[MODE_CALCULATION] = calculatingButton;
  mModeToolButtons[MODE_TUNING] = tuningButton;

  // helper function to get default icon from system or from local icon theme
  auto iconFromTheme = [](const QString &s) {
#ifdef Q_OS_ANDROID
    // Android has no such icons. Show floppy disks like the icons of Windows.
    if (s == "document-save") {
      return QIcon(":/media/icons/floppy-save.png");
    }
    if (s == "document-save-as") {
      return QIcon(":/media/icons/floppy-save-as.png");
    }
#endif
    return QIcon::fromTheme(s, QIcon(":/media/icons/" + s + ".png"));
  };

  // file tool bar, containing most relevant buttons
  mFileToolBar = new QToolBar(tr("Documents and tools"));
  mFileToolBar->setObjectName("fileToolBar");
  addToolBar(Qt::TopToolBarArea, mFileToolBar);
  mFileToolBar->setAllowedAreas(Qt::TopToolBarArea | Qt::LeftToolBarArea);
  mFileToolBar->setMovable(false);
  mFileToolBar->setIconSize(QSize(iconSize, iconSize) * 1.5);
  mFileToolBar->addAction(iconFromTheme("document-new"), tr("New"), this,
                          SLOT(onFileNew()));
  mFileToolBar->addAction(iconFromTheme("document-open"), tr("Open"), this,
                          SLOT(onFileOpen()));
  mFileToolBar->addAction(iconFromTheme("document-save"), tr("Save"), this,
                          SLOT(onFileSave()));
  mFileToolBar->addAction(iconFromTheme("document-save-as"), tr("Save as"),
                          this, SLOT(onFileSaveAs()));
  mFileToolBar->addAction(iconFromTheme("edit-piano-sheet"),
                          tr("Edit piano data sheet"), this,
                          SLOT(onEditPianoDataSheet()));
  mFileToolBar->addAction(QIcon(":/media/icons/tuning-fork.png"),
                          tr("Measure pitch"), this, SLOT(onMeasurePitch()));
  mFileToolBar->addAction(iconFromTheme("edit-clear"),
                          tr("Clear pitch markers"), this,
                          SLOT(onResetRecording()));
  mFileToolBar->addSeparator();
  mFileToolBar->addAction(iconFromTheme("preferences-system"), tr("Options"),
                          this, SLOT(onOptions()));
  mFileToolBar->addAction(QIcon(":/media/icons/mathematical_plot.png"),
                          tr("Graphs"), this, SLOT(onOpenPlots()));
  mFileToolBar->setContextMenuPolicy(Qt::PreventContextMenu);

  QToolBar *helpToolBar = new QToolBar(tr("Help"));
  helpToolBar->setObjectName("helpToolBar");
  addToolBar(Qt::TopToolBarArea, helpToolBar);
  helpToolBar->setMovable(false);
  helpToolBar->setFloatable(false);
  helpToolBar->setAllowedAreas(Qt::TopToolBarArea | Qt::LeftToolBarArea);
  helpToolBar->setIconSize(mFileToolBar->iconSize());
  helpToolBar->setContextMenuPolicy(Qt::PreventContextMenu);

  QWidget *tbStretch = new QWidget;
  helpToolBar->addWidget(tbStretch);
  tbStretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
  tbStretch->setVisible(true);

  helpToolBar->addAction(iconFromTheme("help-contents"), tr("Tutorial"), this,
                         SLOT(onTutorial()));
  // helpToolBar->addAction(iconFromTheme("accessories-text-editor"), tr("Log"),
  // this, SLOT(onViewLog()));
  helpToolBar->addAction(iconFromTheme("help-about"), tr("About"), this,
                         SLOT(onAbout()));

  // main menu icons
#if CONFIG_MENU_ICONS
  ui->action_New->setIcon(iconFromTheme("document-new"));
  ui->actionOpen->setIcon(iconFromTheme("document-open"));
  ui->actionSave->setIcon(iconFromTheme("document-save"));
  ui->actionSave_As->setIcon(iconFromTheme("document-save-as"));
  ui->actionExit->setIcon(iconFromTheme("application-exit"));
  ui->actionEdit_piano_data_sheet->setIcon(iconFromTheme("edit-piano-sheet"));
  ui->actionMeasure_pitch->setIcon(QIcon(":/media/icons/tuning-fork.png"));
  ui->actionClear_pitches->setIcon(iconFromTheme("edit-clear"));
  ui->actionOptions->setIcon(iconFromTheme("preferences-system"));
  ui->actionTutorial->setIcon(iconFromTheme("help-contents"));
  ui->actionView_log->setIcon(iconFromTheme("accessories-text-editor"));
  ui->actionAbout->setIcon(iconFromTheme("help-about"));
#endif

#ifdef Q_OS_DESKTOP
  // enable export button
  QAction *exportAction = new QAction(tr("Export"), ui->menuFile);
  QObject::connect(exportAction, SIGNAL(triggered(bool)), this,
                   SLOT(onExport()));
  ui->menuFile->insertAction(ui->actionShare, exportAction);
  ui->menuFile->insertSeparator(exportAction);
#endif

#if __APPLE__
#if defined(TARGET_IPHONE_SIMULATOR) || defined(TARGET_OS_IPHONE)
  ui->menuBar->setVisible(false);
#endif
#endif

#ifdef __ANDROID__
  // show share button on android
  ui->actionShare->setVisible(true);
#endif // __ANDROID__

#ifndef Q_OS_ANDROID
  // Asks GitHub for the latest release, only if the user selects this entry
  VersionCheck *versionCheck = new VersionCheck(this);
  connect(versionCheck, &VersionCheck::updateAvailable, this,
          &MainWindow::onUpdateAvailable);
  connect(versionCheck, &VersionCheck::upToDate, this, &MainWindow::onUpToDate);
  connect(versionCheck, &VersionCheck::failed, this,
          &MainWindow::onVersionCheckFailed);
  QAction *updateAction =
      new QAction(QIcon(":/media/icons/update-information.png"),
                  tr("Check for updates"), this);
  connect(updateAction, &QAction::triggered, versionCheck, &VersionCheck::start);
  ui->menuHelp->insertAction(ui->actionAbout, updateAction);
#endif // Q_OS_ANDROID

#if EPT_WHATS_THIS_ENABLED
  QAction *whatsThisAction = QWhatsThis::createAction(this);
  whatsThisAction->setIcon(QIcon(":/media/icons/help-context.png"));
  whatsThisAction->setCheckable(true);
  ui->menuHelp->addAction(whatsThisAction);
  helpToolBar->addAction(whatsThisAction);
#endif // EPT_WHATS_THIS_ENABLED

#ifdef Q_OS_ANDROID
  // Offer the menus by a button at the end of the tool bar, a menu bar would
  // take too much of the small height
  ui->menuBar->setVisible(false);
  QMenu *mainMenu = new QMenu(this);

  QPixmap menuPixmap(96, 96);
  menuPixmap.fill(Qt::transparent);
  {
    QPainter painter(&menuPixmap);
    for (int y : {22, 44, 66}) {
      painter.fillRect(12, y, 72, 8, Qt::black);
    }
  }
  QToolButton *menuButton = new QToolButton;
  menuButton->setIcon(QIcon(menuPixmap));
  menuButton->setMenu(mainMenu);
  menuButton->setPopupMode(QToolButton::InstantPopup);
  menuButton->setStyleSheet("QToolButton::menu-indicator { image: none; }");
  helpToolBar->addWidget(menuButton);

  // No submenus, because the touch events of a submenu sometimes go to the main
  // menu, which then closes both. Instead the chosen menu replaces the main menu.
  for (QMenu *menu : {ui->menuFile, ui->menuTools, ui->menuHelp}) {
    QAction *action = mainMenu->addAction(menu->title().remove('&'));
    connect(
        action, &QAction::triggered, menu,
        [menu, menuButton] {
          menu->popup(menuButton->mapToGlobal(QPoint(
              menuButton->width() - menu->sizeHint().width(),
              menuButton->height())));
        },
        Qt::QueuedConnection);
  }

  // Exit is directly in the main menu instead of the file menu
  mainMenu->addSeparator();
  ui->menuFile->removeAction(ui->actionExit);
  ui->actionExit->setText(ui->actionExit->text().remove('&'));
  mainMenu->addAction(ui->actionExit);

  // the entries are short, give the finger more space
  mainMenu->setMinimumWidth(150);

  // there is no title bar, so show the name of the file in the tool bar
  mFileNameLabel = new FileNameLabel;
  helpToolBar->insertWidget(helpToolBar->actions().first(), mFileNameLabel);
  tbStretch->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);

  // The default minimum heights of the graphs and the keyboard add up to more
  // than the height of a phone. The window would then stick out at the top.
  ui->tuningCurveGraphicsView->setMinimumHeight(40);
  ui->fourierSpectrumGraphics->setMinimumHeight(40);
  mKeyboardGraphicsView->setMinimumHeight(40);

  // large keys for the finger, opened by tapping on the keyboard
  new TouchKeyboard(mKeyboardGraphicsView, ui->centralWidget);
#endif

  // create shortcuts
  new QShortcut(QKeySequence(Qt::Key_Tab), this, SLOT(onSelectNextMode()));
  new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Tab), this,
                SLOT(onSelectPreviousMode()));
  new QShortcut(QKeySequence(Qt::Key_F11), this, SLOT(onToggleFullscreen()));
  new QShortcut(QKeySequence(Qt::Key_F), this, SLOT(onToggleFullscreen()));
  new QShortcut(QKeySequence::FullScreen, this, SLOT(onToggleFullscreen()));
  new QShortcut(QKeySequence(Qt::Key_Space), this,
                SLOT(onToggleTuningIndictator()));

  ui->action_New->setShortcut(QKeySequence::New);
  ui->actionOpen->setShortcut(QKeySequence::Open);
  ui->actionSave->setShortcut(QKeySequence::Save);
  ui->actionSave_As->setShortcut(QKeySequence::SaveAs);
  ui->actionExit->setShortcut(QKeySequence::Quit);
  ui->actionOptions->setShortcut(QKeySequence::Preferences);
  ui->actionTutorial->setShortcut(QKeySequence::HelpContents);
  ui->actionEdit_piano_data_sheet->setShortcut(QKeySequence(Qt::Key_F9));

  ui->fourierSpectrumGraphics->setKeyboard(mKeyboardGraphicsView);
  ui->tuningCurveGraphicsView->setKeyboard(mKeyboardGraphicsView);

  QBoxLayout *mainLayout =
      qobject_cast<QBoxLayout *>(centralWidget()->layout());
  mainLayout->setStretch(0, 0);
  mainLayout->setStretch(1, 1);
  mainLayout->setStretch(3, 1);

  mProgressDisplay = new ProgressDisplay(this);
  mRecordingHint = new RecordingHint(ui->graphSplitter);

#if CONFIG_DIALOG_SIZE == 1
  // reset old settings (windows size/position and splitter)
  QSettings settings;
  restoreGeometry(settings.value("geometry/mainwindow").toByteArray());
  restoreState(settings.value("windowState/mainwindow").toByteArray());
  auto readHeights = [&settings](const QString &key, QList<int> &heights) {
    const QVariantList list = settings.value(key).toList();
    for (int i = 0; i < list.size() && i < heights.size(); ++i) {
      if (list[i].toInt() > 0) heights[i] = list[i].toInt();
    }
  };
  readHeights("splitterSizes/graphSplitter", mGraphHeights);
  readHeights("splitterSizes/tuning", mTuningHeights);
  ui->graphSplitter->setSizes(mGraphHeights);
  show();
#else
  SHOW_DIALOG(this);
#endif // CONFIG_DIALOG_SIZE
}

MainWindow::~MainWindow() { delete ui; }

#ifdef Q_OS_ANDROID
void MainWindow::resizeEvent(QResizeEvent *event) {
  QMainWindow::resizeEvent(event);
  // wait until the layout of the tool bar is up to date
  QTimer::singleShot(0, this, &MainWindow::fitModeButtons);
}

void MainWindow::fitModeButtons() {
  // the tuning mode shows most buttons: four modes and two switches
  const int maxButtons = 6;

  const int maxIconSize = ui->modeToolBar->iconSize().height();
  const int height = mOvertoneButton->parentWidget()->parentWidget()->height();
  const int textHeight = mOvertoneButton->sizeHint().height() -
                         mOvertoneButton->iconSize().height();
  const int iconSize =
      std::clamp(height / maxButtons - textHeight, maxIconSize / 3, maxIconSize);

  // if they still do not fit, the buttons can be scrolled with the finger
  for (QToolButton *b :
       mOvertoneButton->parentWidget()->findChildren<QToolButton *>()) {
    b->setIconSize(QSize(iconSize, iconSize));
  }
}
#endif

void MainWindow::init(Core *core) {
  EptAssert(core, "Core is required");
  mCore = core;

  LogV("Creating QMidiAutoConnector");
  mMidiAutoConnector = new QMidiAutoConnector(this);
  connect(mMidiAutoConnector, &QMidiAutoConnector::inputDeviceCreated, this,
          &MainWindow::onMidiInputDeviceCreated);

  qDebug() << "Display size: "
           << QGuiApplication::primaryScreen()->physicalSize();

  mCore->getProjectManager()->setCallback(this);

  // hide some elements
  if (DisplaySizeDefines::getSingleton()->getGraphDisplayMode() ==
      GDM_ONE_VISIBLE) {
    ui->fourierSpectrumGraphics->setVisible(
        false); // only visible during recording

    // hide status bar
    statusBar()->setHidden(true);
  }

  ui->controlLayout->addWidget(mCalculationProgressGroup =
                                   new CalculationProgressGroup(mCore, this));
  mCalculationProgressGroup->setVisible(false); // not visible in idle mode
}

void MainWindow::start() {
  updateVolumeBar();

  // start with a muted microphone (button, level display and recorder)
  mVolumeControlGroup->setMicroMuted(true);

  // init the project manager (load startup file)
  mCore->getProjectManager()->init(mCore);

  // add progress display as listener of the WaveformGenerator
  if (mCore->getSoundGenerator()) {
    mCore->getSoundGenerator()
        ->getSynthesizer()
        .getWaveformGenerator()
        .addListener(mProgressDisplay);
  }

  updateWindowTitle();
}

void MainWindow::closeEvent(QCloseEvent *event) {
  if (mCore->getProjectManager()->onQuit()) {
    mClosing = true;
#if CONFIG_DIALOG_SIZE == 1
    QSettings settings;
    settings.setValue("geometry/mainwindow", saveGeometry());
    settings.setValue("windowState/mainwindow", saveState());
    rememberGraphHeights();
    auto writeHeights = [&settings](const QString &key, const QList<int> &heights) {
      QVariantList list;
      for (int h : heights) list.push_back(QVariant(h));
      settings.setValue(key, list);
    };
    writeHeights("splitterSizes/graphSplitter", mGraphHeights);
    writeHeights("splitterSizes/tuning", mTuningHeights);
#endif

    event->accept();
    QMainWindow::closeEvent(event);
  } else {
    event->ignore();
  }
}

void MainWindow::handleMessage(MessagePtr m) {
  switch (m->getType()) {
  case Message::MSG_PROJECT_FILE: {
    auto mpf(std::static_pointer_cast<MessageProjectFile>(m));
    switch (mpf->getFileMessageType()) {
    case MessageProjectFile::FILE_CREATED:
      statusBar()->showMessage(tr("File created"));
      break;
    case MessageProjectFile::FILE_EDITED:
      statusBar()->showMessage(tr("File edited"));
      break;
    case MessageProjectFile::FILE_OPENED:
      statusBar()->showMessage(tr("File opened"));
      mPitchOutdated = true; // the piano may have been tuned in the meantime
      break;
    case MessageProjectFile::FILE_SAVED:
      statusBar()->showMessage(tr("File saved"));
      showNotice(tr("File saved"));
      break;
    default:
      LogW("MessagePojectFile::Type Not implemented");
      break;
    }

    break;
  }
  case Message::MSG_MODE_CHANGED: {
    auto mmc(std::static_pointer_cast<MessageModeChanged>(m));

    // check the correct tool button
    mModeToolButtons[mmc->getMode()]->setChecked(true);

    emit modeChanged(mmc->getMode());

    mRecordingHint->hide();

    // the microphone is needed for recording and tuning
    if (mmc->getMode() == MODE_RECORDING || mmc->getMode() == MODE_TUNING) {
      mVolumeControlGroup->setMicroMuted(false);
    }

    // hide all groups first and enable if required
    if (mCalculationProgressGroup) {
      mCalculationProgressGroup->setVisible(false);
    }

    // ask user if he wants to save
    if (mCore && mCore->getProjectManager()->hasChangesInFile()) {
      if (DoNotShowAgainMessageBox::show(
              DoNotShowAgainMessageBox::MODE_CHANGE_SAVE, this) ==
          QMessageBox::Yes) {
        // save
        if (mCore->getProjectManager()->onSaveFile() ==
            ProjectManagerAdapter::R_CANCELED) {
          // if the user cancels the dialog, reset the save state of the dialog
          SettingsForQt::getSingleton().setDoNotShowAgainMessageBox(
              DoNotShowAgainMessageBox::MODE_CHANGE_SAVE, false, -1);
        }
      }
    }

    // display
    if (mmc->getMode() == MODE_CALCULATION) {
      // hide first for correct sizing
      mCalculationProgressGroup->setVisible(true);
    }
    updateGraphs(mmc->getMode());

    if (mmc->getMode() == MODE_TUNING) {

      // perform a small check if tuning is possible
      int missingKeyRecordings = 0;
      int missingComputedFrequencies = 0;

      for (const Key &key :
           mCore->getPianoManager()->getPiano().getKeyboard().getKeys()) {
        if (!key.isRecorded()) {
          missingKeyRecordings++;
        }
        if (key.getComputedFrequency() <= 0) {
          missingComputedFrequencies++;
        }
      }

      // print the result of the check
      // (recordings are not needed if the tuning curve is complete)
      if (missingKeyRecordings > 0 && missingComputedFrequencies > 0 &&
          !DoNotShowAgainMessageBox::doNotShowAgain(
              DoNotShowAgainMessageBox::NOT_ALL_KEYS_RECORDED)) {
        // manually check if reshow, that we reach other else and if's
        // we do not want to show more than one box at a time
        DoNotShowAgainMessageBox::show(
            DoNotShowAgainMessageBox::NOT_ALL_KEYS_RECORDED, this);
      } else if (missingComputedFrequencies == mCore->getPianoManager()
                                                   ->getPiano()
                                                   .getKeyboard()
                                                   .getNumberOfKeys()) {
        DoNotShowAgainMessageBox::show(
            DoNotShowAgainMessageBox::TUNING_CURVE_NOT_CALCULATED, this);
      } else if (missingComputedFrequencies > 0) {
        DoNotShowAgainMessageBox::show(
            DoNotShowAgainMessageBox::TUNING_CURVE_NEEDS_UPDATE, this);
      }
    } else {
    }

    updateFrequency(mKeyboardGraphicsView->getSelectedKey());

    // After tuning a piano that was far away from the concert pitch, the old
    // offset is no longer valid. Measure it again before recording the keys.
    if (mmc->getMode() == MODE_TUNING) {
      mPitchOutdated = true;
    }
    if (mmc->getMode() == MODE_RECORDING && mPitchOutdated &&
        !mPitchDialogOpen &&
        mCore->getPianoManager()->getPiano().hasPitchOffset()) {
      QTimer::singleShot(0, this, SLOT(onMeasurePitch()));
    }
    break;
  }
  case Message::MSG_OPTIONS_CHANGED:
    // the stroboscope can also be switched in the options dialog
    mStroboscopeButton->setChecked(
        SettingsForQt::getSingleton().isStroboscopeActive());
    break;
  case Message::MSG_RECORDING_STARTED:
    statusBar()->showMessage(tr("Recording keystroke"));
    mRecordingHint->hide();
    if (DisplaySizeDefines::getSingleton()->getGraphDisplayMode() ==
        GDM_ONE_VISIBLE && !mTuningArrangement) {
      ui->tuningCurveGraphicsView->setVisible(false);
      ui->fourierSpectrumGraphics->setVisible(true);
    }
    mSignalAnalyzerGroup->setFrequency("-");
    break;
  case Message::MSG_SIGNAL_ANALYSIS: {
    auto msa(std::static_pointer_cast<MessageSignalAnalysis>(m));
    if (msa->status() == MessageSignalAnalysis::Status::STARTED) {
      statusBar()->showMessage(tr("Signal analysis started"));
    } else {
      if (DisplaySizeDefines::getSingleton()->getGraphDisplayMode() ==
          GDM_ONE_VISIBLE && !mTuningArrangement) {
        ui->fourierSpectrumGraphics->setVisible(false);
        ui->tuningCurveGraphicsView->setVisible(true);
      }
      switch (msa->result()) {
      case MessageSignalAnalysis::Result::SUCCESSFULL:
        statusBar()->showMessage(tr("Signal analysis ended"));
        break;
      case MessageSignalAnalysis::Result::NOT_RECOGNIZED:
        statusBar()->showMessage(tr("Signal analysis failed"));
        showRecordingHint(*msa);
        break;
      case MessageSignalAnalysis::Result::NO_TONE:
        statusBar()->showMessage(tr("Signal analysis failed"));
        showRecordingHint(*msa);
        break;
      case MessageSignalAnalysis::Result::DISCARDED:
        // the user has muted the microphone, no need to complain
        statusBar()->clearMessage();
        break;
      case MessageSignalAnalysis::Result::INVALID:
        statusBar()->showMessage(tr("Signal analysis failed"));
        showRecordingHint(*msa);
        if (!mClosing && mCurrentMode == MODE_RECORDING) {
          if (msa->invalidAttempts() >=
              MAX_NUMBER_OF_INVALID_RECORDINGS_BEFORE_USER_INFORMATION) {
            LogD("Maximum number of invalid recordings reached. Trying to "
                 "inform the user.");
            DoNotShowAgainMessageBox::show(
                DoNotShowAgainMessageBox::FORCE_RECORDING_INFORMATION, this);
          }
        }
      }
    }
    break;
  }
  case Message::MSG_KEY_SELECTION_CHANGED: {
    auto mksc(std::static_pointer_cast<MessageKeySelectionChanged>(m));
    updateNoteName(mksc->getKeyNumber());
    mRecordingHint->hide();
    updateFrequency(mksc->getKey());
    break;
  }
  case Message::MSG_FINAL_KEY: {
    auto message(std::static_pointer_cast<MessageFinalKey>(m));
    auto keyptr = message->getFinalKey(); // get shared pointer to the new key
    // While tuning, this message is also sent for other keys whose overpull has
    // changed. Show only the frequency of the selected key.
    if (message->getKeyNumber() == mKeyboardGraphicsView->getSelectedKeyIndex()) {
      updateFrequency(keyptr.get());
      showDoubtfulRecordingHint(message->getKeyNumber(), *keyptr);
    }
    break;
  }
  case Message::MSG_CALCULATION_PROGRESS: {
    auto mcp(std::static_pointer_cast<MessageCaluclationProgress>(m));
    switch (mcp->getCalculationType()) {
    case MessageCaluclationProgress::CALCULATION_FAILED:
      statusBar()->showMessage(tr("Calculation failed"));
      break;
    case MessageCaluclationProgress::CALCULATION_ENDED:
      statusBar()->showMessage(tr("Calculation ended"));
      break;
    case MessageCaluclationProgress::CALCULATION_STARTED:
      statusBar()->showMessage(tr("Calculation started"));
      break;
    default:
      break;
    }
    break;
  }
  default:
    break;
  }
}

void MainWindow::changesInFileUpdated(bool) { updateWindowTitle(); }

void MainWindow::updateNoteName(int key) {
  QString text(QString::fromStdString(
      mCore->getPianoManager()->getPiano().getKeyboard().getNoteName(key)));
  // add super script to #
  text.replace("#", "<sup>#</sup>");
  // text.replace(QRegExp("([0-9])"), "<sub>\\1</sub>");
  mSignalAnalyzerGroup->setKey(text);
}

void MainWindow::showRecordingHint(const MessageSignalAnalysis &message) {
  if (mClosing || mCurrentMode != MODE_RECORDING) {
    return;
  }

  if (message.result() == MessageSignalAnalysis::Result::NOT_RECOGNIZED) {
    mRecordingHint->showHint(tr("Not saved: signal analysis failed"),
                             tr("Please play the key again."));
    return;
  }

  if (message.result() == MessageSignalAnalysis::Result::NO_TONE) {
    mRecordingHint->showHint(tr("Not saved: no piano tone recognized"),
                             tr("Please play the key again."));
    return;
  }

  const Keyboard &keyboard = mCore->getPianoManager()->getPiano().getKeyboard();
  const QString detected =
      QString::fromStdString(keyboard.getNoteName(message.detectedKey()));
  const QString selected =
      QString::fromStdString(keyboard.getNoteName(message.selectedKey()));

  mRecordingHint->showHint(
      message.selectedKey() < 0
          ? tr("Not saved: %1 detected, but no key is selected").arg(detected)
          : tr("Not saved: %1 detected, but %2 is selected")
                .arg(detected, selected),
      tr("To record %1, select it on the screen first and play it again.")
          .arg(detected));
}

void MainWindow::showDoubtfulRecordingHint(int keynumber, const Key &key) {
  if (mClosing || mCurrentMode != MODE_RECORDING) {
    return;
  }

  // A larger distance to the neighboring keys is unusual even if the piano is
  // out of tune. Probably another key or a noise was recorded.
  const double maximalDistance = 50;
  const double distance = RecordingRating::getNeighborDistance(
      mCore->getPianoManager()->getPiano(), keynumber,
      key.getRecordedFrequency());
  if (qAbs(distance) > maximalDistance) {
    const int cents = qRound(qAbs(distance));
    mRecordingHint->showHint(
        distance > 0
            ? tr("Saved, but %1 cents higher than the neighboring keys").arg(cents)
            : tr("Saved, but %1 cents lower than the neighboring keys").arg(cents),
        tr("If the key does not really sound that way, please play it again."));
    return;
  }

  if (RecordingRating(key).isDisturbed()) {
    mRecordingHint->showHint(tr("Saved, but with a disturbing noise"),
                             tr("Please play the key again."));
  }
}

void MainWindow::rememberGraphHeights() {
  // order in the splitter: tuning curve, spectrum, tuning indicator
  const QList<int> sizes = ui->graphSplitter->sizes();
  if (sizes.size() < 3) return;
  QList<int> &heights = mTuningArrangement ? mTuningHeights : mGraphHeights;
  const int lower = mTuningArrangement ? sizes[2] : sizes[1];
  // hidden graphs have the height zero, keep the last arrangement in this case
  if (sizes[0] > 0 && lower > 0) {
    heights = QList<int>() << sizes[0] << lower;
  }
}

void MainWindow::updateGraphs(OperationMode mode) {
  rememberGraphHeights();

  const bool tuning = (mode == MODE_TUNING);
  const bool oneGraph = DisplaySizeDefines::getSingleton()->getGraphDisplayMode() ==
                        GDM_ONE_VISIBLE;
  mTuningArrangement = tuning;

  ui->tuningCurveGraphicsView->setVisible(!tuning || mTuningCurveButton->isChecked());
  ui->fourierSpectrumGraphics->setVisible(!tuning && !oneGraph);
  mTuningIndicatorGroup->setVisible(tuning);

  mOvertoneButton->setVisible(!tuning);
  mTuningCurveButton->setVisible(tuning);
  mStroboscopeButton->setVisible(tuning);
#ifdef Q_OS_ANDROID
  mTuningCurveButton->setVisible(false);
  mSpectrumButton->setVisible(tuning);
  // leave more space for the displays
  mVolumeControlGroup->setFlat(tuning);
#endif

  ui->graphSplitter->setSizes(
      tuning ? QList<int>() << mTuningHeights[0] << 0 << mTuningHeights[1]
             : QList<int>() << mGraphHeights[0] << mGraphHeights[1] << 0);
}

void MainWindow::updateFrequency(const Key *key) {
  if (!key) {
    mSignalAnalyzerGroup->setFrequency(QString("-"));
  } else {
    double frequency = key->getRecordedFrequency();
    if (mCurrentMode == MODE_TUNING) {
      frequency = key->getTunedFrequency();
    }
    mSignalAnalyzerGroup->setFrequency(QString("%1").arg(frequency, 0, 'f', 1));
  }
}

void MainWindow::updateWindowTitle() {
  const QString filePath = QString::fromStdWString(
      mCore->getProjectManager()->getCurrentFilePath());
#ifdef Q_OS_ANDROID
  // This function is called for every key whose data changes, for example many
  // times per second during a calculation. QFileInfo would ask the system for the
  // name each time, which takes far too long.
  const QString fileName = FileNameLabel::nameOfFile(filePath);
#else
  const QString fileName = QFileInfo(filePath).fileName();
#endif
  QString asterix = mCore->getProjectManager()->hasChangesInFile() ? "*" : "";
  QString pianoName(
      QString::fromStdWString(mCore->getPianoManager()->getPiano().getName()));

  QString title = tr("Entropy Tuner");
  if (pianoName.isEmpty() == false) {
    title = "[" + pianoName + "] - " + title;
  }
  if (fileName.isEmpty() == false) {
    title = fileName + asterix + " - " + title;
  }
  setWindowTitle(title);

#ifdef Q_OS_ANDROID
  mFileNameLabel->setFileName(fileName.isEmpty() ? pianoName : fileName,
                              asterix.isEmpty() == false);
#endif
}

void MainWindow::updateVolumeBar() {
  mVolumeControlGroup->updateLevels(mCore->getAudioRecorder()->getStopLevel(),
                                    AudioRecorder::LEVEL_TRIGGER);
}

void MainWindow::onOpenSoundControl() {
  QList<QPair<QString, QStringList>> programNames;
#ifdef __linux__
  programNames.append(qMakePair(QString("pavucontrol"), QStringList()));
  programNames.append(
      qMakePair(QString("gnome-control-center"), QStringList() << "sound"));
#elif __APPLE__
  // not supported yet
  programNames.append(qMakePair(
      QString("open"),
      QStringList() << "/System/Library/PreferencePanes/Sound.prefPane/"));
#elif _WIN32
  // untested, see http://support.microsoft.com/kb/192806/de
  programNames.append(
      qMakePair(QString("control"), QStringList() << "mmsys.cpl" << "sounds"));
#endif

#ifdef QT_NO_PROCESS
  // no processes allowed on the platform (e.g. windows RT)
#else
  QProcess *process = new QProcess(this);
  for (auto &program : programNames) {
    process->start(program.first, program.second);
    if (process->waitForStarted()) {
      LogI("Sound control program '%s' started",
           program.first.toStdString().c_str());
      return;
    }
  }

  // no program could be started
  QMessageBox::warning(this, tr("Warning"),
                       tr("Unable to find a supported sound control."));
#endif
}

bool MainWindow::isSoundControlSupported() {
#ifdef __ANDROID__
  return false;
#elif __APPLE__
#if TARGET_IPHONE_SIMULATOR
  return false;
#elif TARGET_OS_IPHONE
  return false;
#endif
#endif

  return true;
}

void MainWindow::onResetNoiseLevel() {
  mCore->getAudioRecorder()->resetInputLevelControl();
}

void MainWindow::onToggleMicroMute(bool checked) {
  mCore->getAudioInput()->suspend(checked);
}

void MainWindow::onToggleSpeakerMute(bool checked) {
  mCore->getAudioPlayer()->suspend(checked);
}

void MainWindow::onFileNew() { mCore->getProjectManager()->onNewFile(); }

void MainWindow::showNotice(const QString &text) {
  // Small screens have no status bar, so show the text for a short time on top
  // of the window
  if (!statusBar()->isHidden()) {
    return;
  }
  if (!mNotice) {
    mNotice = new QLabel(this);
    mNotice->setAttribute(Qt::WA_TransparentForMouseEvents);
    mNotice->setStyleSheet("color: black; background: white;"
                           " border: 2px solid gray; padding: 12px;");
    mNoticeTimer = new QTimer(this);
    mNoticeTimer->setSingleShot(true);
    connect(mNoticeTimer, &QTimer::timeout, mNotice, &QWidget::hide);
  }
  mNotice->setText(text);
  mNotice->adjustSize();
  mNotice->move(rect().center() - mNotice->rect().center());
  mNotice->show();
  mNotice->raise();
  mNoticeTimer->start(3000);
}

void MainWindow::saveOnce(const std::function<void()> &save) {
  // Clicks during saving are delivered afterwards. Each of them would save the
  // whole file once more, and the application would not react for a long time.
  if (mSaving) {
    return;
  }
  mSaving = true;
  const auto finish = qScopeGuard([this] {
    QTimer::singleShot(300, this, [this] { mSaving = false; });
  });
  save();
}

void MainWindow::onFileSave() {
  saveOnce([this] {
#ifdef Q_OS_ANDROID
    // It is easy to tap on the button by mistake, so ask before overwriting a
    // file. A new piano has no file yet, then the file dialog is shown.
    const QString filePath = QString::fromStdWString(
        mCore->getProjectManager()->getCurrentFilePath());
    if (!filePath.isEmpty() &&
        QMessageBox::question(
            this, tr("Save"),
            tr("Do you want to overwrite the file \"%1\"?")
                .arg(FileNameLabel::nameOfFile(filePath)),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
      return;
    }
#endif
    mCore->getProjectManager()->onSaveFile();
  });
}

void MainWindow::onFileSaveAs() {
  saveOnce([this] { mCore->getProjectManager()->onSaveFileAs(); });
}

void MainWindow::onFileOpen() { mCore->getProjectManager()->onOpenFile(); }

void MainWindow::onFileShare() {
  if (mCore->getProjectManager()->onShare() !=
      ProjectManagerAdapter::R_ACCEPTED) {
    QMessageBox::information(
        this, tr("Canceled"),
        tr("You need to save the file before you can share it."));
  }
}

void MainWindow::onEditPianoDataSheet() {
  mCore->getProjectManager()->onEditFile();
}

void MainWindow::onResetRecording() {
  if (DoNotShowAgainMessageBox::show(DoNotShowAgainMessageBox::RESET_PITCHES,
                                     this) == QMessageBox::Yes) {
    mCore->getPianoManager()->resetPitches();
  }
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Measure how far the piano is away from the concert pitch
///
/// The user strikes A4 and selects the target. Then the program either
/// switches to the tuning mode with a typical tuning curve or stays in the
/// recording mode, where the offset is used to recognize the keys.
///////////////////////////////////////////////////////////////////////////////

void MainWindow::onMeasurePitch() {
  if (mPitchDialogOpen) {
    return;
  }
  mPitchDialogOpen = true;

  mModeToolButtons[MODE_RECORDING]->setChecked(true);
  mVolumeControlGroup->setMicroMuted(false);
  MessageHandler::send<MessagePitchMeasurement>(
      MessagePitchMeasurement::Status::REQUESTED);

  PianoManager *manager = mCore->getPianoManager();
  PitchDialog dialog(manager->getPiano(), this);
  if (dialog.exec() == QDialog::Accepted) {
    mPitchOutdated = false;
    manager->setPitch(dialog.getMeasuredPitch(), dialog.getTargetPitch());
    if (dialog.isRoughTuningSelected() && manager->setTypicalTuningCurve()) {
      mModeToolButtons[MODE_TUNING]->setChecked(true);
    }
  } else {
    MessageHandler::send<MessagePitchMeasurement>(
        MessagePitchMeasurement::Status::CANCELED);
  }

  // A4 was forced for the measurement, return to the normal selection
  const int keyA4 = manager->getPiano().getKeyboard().getKeyNumberOfA4();
  MessageHandler::send<MessageKeySelectionChanged>(
      keyA4, manager->getPiano().getKeyPtr(keyA4));
  mPitchDialogOpen = false;
}

void MainWindow::onOptions() {
  options::OptionsDialog options(this);
  options.exec();
}

void MainWindow::onOpenPlots() {
  PlotsDialog pd(mCore->getPianoManager()->getPiano(), this);
  pd.exec();
}

void MainWindow::onTutorial() {
  QDialog helpDialog(this, Qt::Window);

  // if in non maximized mode, the dialog has a size of half the main window
  QRect mwRect(this->geometry());
  helpDialog.setGeometry(mwRect.x() + mwRect.width() / 4,
                         mwRect.y() + mwRect.height() / 4, mwRect.width() / 2,
                         mwRect.height() / 2);

  // create elements
  QVBoxLayout *mainLayout = new QVBoxLayout;
  helpDialog.setLayout(mainLayout);
  QTextBrowser *edit = new QTextBrowser;
  mainLayout->addWidget(edit);
  edit->setOpenExternalLinks(true);
  edit->setReadOnly(true);
  QString languageStr(QLocale().name());
  languageStr = languageStr.left(languageStr.indexOf("_"));
  QFile manual(":/tutorial/tutorial_" + languageStr + ".html");

  // function to read all text from the given file
  auto readAllFromFile = [](QFile &f) {
    QTextStream in(&f);
    return in.readAll();
  };

  // load manual logic (use english if language not found)
  QString text;
  if (!manual.open(QFile::ReadOnly | QFile::Text)) {
    LogW("Manual not found for language %s. Using english as fallback.",
         languageStr.toStdString().c_str());

    // use english as fallback
    QFile enManual(":/tutorial/tutorial_en.html");
    if (!enManual.open(QFile::ReadOnly | QFile::Text)) {
      LogE(
          "Engish manual not found. Maybe the location of the manual changed?");
      text = "No manual found. Please use the online manual instead.";
    } else {
      text = readAllFromFile(enManual);
    }
  } else {
    text = readAllFromFile(manual);
  }

  // replace media content
  text.replace(QRegularExpression("SRC=\"([^\"]*)\""),
               "SRC=\":/tutorial/\\1\"");
  edit->setText(text);
  edit->setTextInteractionFlags(Qt::LinksAccessibleByMouse |
                                Qt::LinksAccessibleByKeyboard);

  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  mainLayout->addWidget(buttons);

  QObject::connect(buttons, SIGNAL(rejected()), &helpDialog, SLOT(reject()));

  QScroller::grabGesture(edit);

#ifdef Q_OS_ANDROID
  // has to be set before the dialog is shown, see SHOW_DIALOG in qtconfig.h
  helpDialog.setModal(true);
#endif

  // show maximized as default
  helpDialog.showMaximized();
  helpDialog.exec();
}

void MainWindow::onManual() {
  QDesktopServices::openUrl(
      QUrl(serverinfo::getManualFileAddress(
               SettingsForQt::getSingleton().getUserLanguageId())
               .c_str()));
}

void MainWindow::onAbout() {
  AboutDialog d(this, mIconPostfix);
  d.exec();
}

void MainWindow::onViewLog() {
  LogViewer logViewer(LogViewer::CURRENT_LOG, this);
  logViewer.exec();
}

void MainWindow::onModeIdle(bool checked) {
  if (checked) {
    setMode(MODE_IDLE);
  }
}

void MainWindow::onModeRecord(bool checked) {
  if (checked) {
    setMode(MODE_RECORDING);
  }
}

void MainWindow::onModeCalculate(bool checked) {
  if (checked) {
    setMode(MODE_CALCULATION);
  }
}

void MainWindow::onModeTune(bool checked) {
  if (checked) {
    setMode(MODE_TUNING);
  }
}

void MainWindow::onSelectNextMode() {
  OperationMode mode =
      static_cast<OperationMode>((mCurrentMode + 1) % MODE_COUNT);
  mModeToolButtons[mode]->setChecked(true);
}

void MainWindow::onSelectPreviousMode() {
  OperationMode mode =
      static_cast<OperationMode>((mCurrentMode - 1 + MODE_COUNT) % MODE_COUNT);
  mModeToolButtons[mode]->setChecked(true);
}

void MainWindow::onToggleFullscreen() {
  if (this->windowState() & Qt::WindowFullScreen) {
    showNormal();
  } else {
    showFullScreen();
  }
}

void MainWindow::onToggleTuningIndictator() {
  // the stroboscope is only visible in the tuning mode
  if (mTuningArrangement) mStroboscopeButton->toggle();
}

void MainWindow::onExport() { mCore->getProjectManager()->onExport(); }

void MainWindow::onUpdateAvailable(const QString &version) {
  if (QMessageBox::question(
          this, tr("Check for updates"),
          tr("Version %1 is available, version %2 is installed. Do you want to "
             "open the download page in the browser?")
              .arg(version, QString(EPT_VERSION_STRING))) == QMessageBox::Yes) {
    QDesktopServices::openUrl(
        QUrl(QString::fromStdString(serverinfo::LATEST_RELEASE_ADDRESS)));
  }
}

void MainWindow::onUpToDate() {
  QMessageBox::information(
      this, tr("Check for updates"),
      tr("The installed version %1 is up to date.").arg(QString(EPT_VERSION_STRING)));
}

void MainWindow::onVersionCheckFailed() {
  // The browser may work although the program has no access to the internet
  if (QMessageBox::question(
          this, tr("Check for updates"),
          tr("The latest version could not be determined. Do you want to open "
             "the download page in the browser?")) == QMessageBox::Yes) {
    QDesktopServices::openUrl(
        QUrl(QString::fromStdString(serverinfo::LATEST_RELEASE_ADDRESS)));
  }
}

void MainWindow::onMidiInputDeviceCreated(const QMidiInput *input) {
  connect(input, &QMidiInput::notify, this, &MainWindow::onMidiMessageReceived);
}

void MainWindow::onMidiMessageReceived(const QMidiMessage &message) {
  mCore->getMidiInterface()->receiveMessage(
      message.byte0(), message.byte1(), message.byte2(), message.timestamp());
}
