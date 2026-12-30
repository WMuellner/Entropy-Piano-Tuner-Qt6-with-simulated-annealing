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

#include "aboutdialog.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScroller>
#include <QTextBrowser>
#include <QThread>
#include <QVBoxLayout>

#include "core/system/eptexception.h"
#include "core/system/log.h"
#include "core/system/serverinfo.h"
#include "core/system/version.h"
#include "qtconfig.h"

AboutDialog::AboutDialog(QWidget *parent, QString iconPostfix)
    : QDialog(parent, Qt::Window) {
  EptAssert(parent, "Parent required for size");
  setModal(true);

  QRect r(parent->geometry());
  setGeometry(r.left() + r.width() / 4, r.top() + r.height() / 4, r.width() / 2,
              r.height() / 2);
  setWindowTitle(tr("About"));
  QVBoxLayout *mainLayout = new QVBoxLayout;
  mainLayout->setSpacing(0);
  setLayout(mainLayout);

  QHBoxLayout *titleLayout = new QHBoxLayout;
  mTitleBarLayout = titleLayout;
  mainLayout->addLayout(titleLayout);

  titleLayout->addWidget(
      new QLabel(QString("<h1>%1 %2</h1>")
                     .arg(tr("Entropy Tuner"), EPT_VERSION_STRING)));
  titleLayout->addStretch();

  QLabel *webpage = new QLabel(QString::fromStdString(
      "<a href=\"" + serverinfo::REPOSITORY_ADDRESS +
      "\">GitHub</a> - <a href=\"" + serverinfo::REPOSITORY_ADDRESS +
      "/issues\">Feedback</a>"));
  QObject::connect(webpage, SIGNAL(linkActivated(QString)), this,
                   SLOT(onOpenAboutLink(QString)));
  mainLayout->addWidget(webpage);

  QString iconPath = ":/media/images/icon_256x256" + iconPostfix + ".png";
  QTextBrowser *text = new QTextBrowser;
  text->setStyleSheet("background-color: transparent;");
  text->setFrameShape(QFrame::NoFrame);
  text->setOpenLinks(false);
  QObject::connect(text, SIGNAL(anchorClicked(QUrl)), this,
                   SLOT(onOpenAboutUrl(QUrl)));
  mainLayout->addWidget(text);

  // __TIMESTAMP__ would be the date of the source file, not of the build
  const QDateTime compileTime = QLocale::c().toDateTime(
      QString(__DATE__).simplified() + " " + __TIME__, "MMM d yyyy HH:mm:ss");

  const QString buildText =
      tr("Built on %1")
          .arg(QLocale().toString(compileTime, QLocale::LongFormat));
  const QString buildByText =
      tr("by %1 and %2")
          .arg("Prof. Dr. Haye Hinrichsen", "Christoph Wick M.Sc.");
  const QString modifiedVersionText =
      tr("Modified version, %1: %2 (based on %3)")
          .arg("2026", "Walter Müllner", "Haye Hinrichsen");

  QString dependenciesText = tr("Based on");
  dependenciesText.append(" <a href=\"Qt\">Qt</a>, <a "
                          "href=\"https://gitlab.com/tp3/qtmidi\">QtMidi</a>, "
                          "<a href=\"http://qwt.sf.net\">Qwt</a>, <a "
                          "href=\"https://www.fftw.org\">fftw3</a>");
#if defined(Q_OS_ANDROID)
  dependenciesText.append(
      ", <a "
      "href=\"https://github.com/kshoji/USB-MIDI-Driver\">USB-Midi-Driver</a>");
#endif

  // Year of the original program as in the headers of its source files, not the
  // year of the build. The changes are named in modifiedVersionText.
  const QString copyrightText =
      tr("Copyright %1 Dept. of Theor. Phys. III, University of Würzburg.")
          .arg("2016");
  const QString modificationsCopyrightText =
      tr("Modifications: Copyright %1 %2").arg("2026", "Walter Müllner");
  const QString licenseText =
      tr("This software is licensed under the terms of the %1. The source code "
         "can be accessed at %2.")
          .arg(
              "<a "
              "href=\"http://www.gnu.org/licenses/"
              "gpl-3.0-standalone.html\">GPLv3</a>",
              QString::fromStdString("<a href=\"" +
                                     serverinfo::REPOSITORY_ADDRESS +
                                     "\">GitHub</a>"));
  // This program is based on the Entropy Piano Tuner, name the original here
  const QString originalVersionText =
      tr("Original version: %1, Qt 6 port: %2")
          .arg(
              "<a "
              "href=\"https://gitlab.com/tp3/Entropy-Piano-Tuner\">Entropy Piano "
              "Tuner (GitLab)</a>",
              "<a "
              "href=\"https://github.com/smcoppola/"
              "Entropy-Piano-Tuner-Qt6\">GitHub</a>");

  const QString warrantyText =
      tr("The program is provided AS IS with NO WARRANTY OF ANY KIND, "
         "INCLUDING THE WARRANTY OF DESIGN, MERCHANTABILITY AND FITNESS FOR A "
         "PARTICULAR PURPOSE.");

  const QString acknowledgementsText =
      tr("We thank all those who have contributed to the project:") +
      " Prof. Dr. S. R. Dahmen, A. Frick, A. Heilrath, M. Jiminez, Prof. Dr. "
      "W. Kinzel, M. Kohl, L. Kusmierz, Prof. Dr. A. C. Lehmann, B. Olbrich., "
      "Dr. J. Um, Zhou Ying, Xavier Monnin";

  auto makeParagraphTags = [](const QString &t) { return "<p>" + t + "</p>"; };
  QString completeText;
  completeText.append("<html><img src=\"" + iconPath +
                      "\" style=\"float: left;\"/>");

  completeText.append(makeParagraphTags(buildByText));
  completeText.append(makeParagraphTags(modifiedVersionText));
  completeText.append(makeParagraphTags(buildText));
  completeText.append(makeParagraphTags(dependenciesText));
  completeText.append(makeParagraphTags(copyrightText));
  completeText.append(makeParagraphTags(modificationsCopyrightText));
  completeText.append(makeParagraphTags(licenseText));
  completeText.append(makeParagraphTags(originalVersionText));
  completeText.append(makeParagraphTags(warrantyText));
  completeText.append(makeParagraphTags(acknowledgementsText));

  completeText.append("</html>");

  text->setHtml(completeText);

  QHBoxLayout *okButtonLayout = new QHBoxLayout;
  okButtonLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->addLayout(okButtonLayout);
  okButtonLayout->addStretch();

  QPushButton *okButton = new QPushButton(tr("Ok"));
  okButtonLayout->addWidget(okButton);

  QObject::connect(okButton, SIGNAL(clicked()), this, SLOT(accept()));

  QScroller::grabGesture(text);
  text->setReadOnly(true);
  text->setTextInteractionFlags(Qt::LinksAccessibleByMouse |
                                Qt::LinksAccessibleByKeyboard);

  SHOW_DIALOG(this);
}

void AboutDialog::onOpenAboutUrl(QUrl url) {
  if (url.toString() == "Qt") {
    QMessageBox::aboutQt(this);
  } else {
    QDesktopServices::openUrl(url);
  }
}

void AboutDialog::onOpenAboutLink(QString link) {
  QDesktopServices::openUrl(QUrl::fromUserInput(link));
}
