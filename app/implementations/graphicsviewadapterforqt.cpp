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

#include "graphicsviewadapterforqt.h"

#include "../core/drawers/drawerbase.h"
#include "../core/math/mathtools.h"
#include "../core/system/eptexception.h"
#include "graphicsitemforqt.h"
#include <QGraphicsSimpleTextItem>
#include <QApplication>
#include <QFont>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QTextDocument>
#include <QTextOption>
#include <QGraphicsTextItem>
#include <algorithm>
#include <cmath>
#include <utility>

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor.
/// \param parent : The parent widget
/// \param drawer : The drawer that draws into this graphics view
/// \param sceneRect : The scene rectange for QGraphicsView
///
///////////////////////////////////////////////////////////////////////////////

GraphicsViewAdapterForQt::GraphicsViewAdapterForQt(QWidget *parent,
                                                   DrawerBase *drawer,
                                                   QRectF sceneRect)
    : QGraphicsView(parent), GraphicsViewAdapter(), mDrawer(drawer),
      mScene(sceneRect), mSceneRect(sceneRect) {
  setScene(&mScene);

  // antialiasing for nice lines
  setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
}

//-----------------------------------------------------------------------------
//                                Destructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Destructor, removing all graphics items from the list
///////////////////////////////////////////////////////////////////////////////

GraphicsViewAdapterForQt::~GraphicsViewAdapterForQt() {
  // upon delete the QGraphicItems may not be deleted,
  // this was already done by the QGraphicsView
  for (GraphicsItem *item : getGraphicItems()) {
    // so set them to 0
    static_cast<GraphicsItemForQt *>(item)->setItem(nullptr);
  }
}

//-----------------------------------------------------------------------------
//                        Modify the scene rectangle
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Setter function for the scene rectangle.
/// \param rect : The new scene rect of QGraphicsView
///
/// Changing the scene rect will also force the drawer to redraw.
///////////////////////////////////////////////////////////////////////////////

void GraphicsViewAdapterForQt::setSceneRect(const QRectF &rect) {
  mSceneRect = rect;
  mDrawer->redraw(true); // force redraw
}

//-----------------------------------------------------------------------------
//                              Show the scene
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Show the scene (reimplemented show event).
/// \param event : The QShowEvent event
///
/// This function fits the mSceneRect into the view of the QGraphicsViewer.
///////////////////////////////////////////////////////////////////////////////

void GraphicsViewAdapterForQt::showEvent(QShowEvent *event) {
  fitInView(mScene.sceneRect());
  QGraphicsView::showEvent(event);
}

//-----------------------------------------------------------------------------
//                            Resize the scene
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Resize the scene (reimplemented resize event).
/// \param event : The QResizeEvent event
///
/// This function resizes the existing mSceneRect in the QGraphicsViewer.
///////////////////////////////////////////////////////////////////////////////

void GraphicsViewAdapterForQt::resizeEvent(QResizeEvent *event) {
  fitInView(mScene.sceneRect());
  QGraphicsView::resizeEvent(event);
}

//-----------------------------------------------------------------------------
//                              Clear the scene
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Clear the scene.
///
/// This function clears the QGraphicsScene and calls
/// GraphicsViewAdapter::clear()
///////////////////////////////////////////////////////////////////////////////

void GraphicsViewAdapterForQt::clear() {
  GraphicsViewAdapter::clear();
  mScene.clear();
  mLeftScaleLabels.clear();
  mRightScaleLabels.clear();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

GraphicsItem *GraphicsViewAdapterForQt::drawLine(double x1, double y1,
                                                 double x2, double y2,
                                                 PenType pen) 
{
//	allow for some space at left/right outside of drawing area)

  if (x1 < -0.1 || x1 > 1.1) {
    return nullptr;
  }
  if (y1 < 0 || y1 > 1) {
    return nullptr;
  }
  if (x2 < -0.1 || x2 > 1.1) {
    return nullptr;
  }
  if (y2 < 0 || y2 > 1) {
    return nullptr;
  }
  QGraphicsLineItem *line(
      mScene.addLine(convertRelToAbsLine(0, 0, x2 - x1, y2 - y1), getPen(pen)));
  line->setPos(convertRelToAbs(QPointF(x1, y1)));
  return new GraphicsItemForQt(this, line);
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

GraphicsItem *
GraphicsViewAdapterForQt::drawChart(const std::vector<Point> &points,
                                    PenType pen) {
  if (points.size() <= 1) {
    return nullptr;
  }

  QPainterPath path;
  size_t firstValidPointIndex = 0;
  for (; firstValidPointIndex < points.size(); firstValidPointIndex++) {
    if (points[firstValidPointIndex].x < 0 ||
        points[firstValidPointIndex].x > 1) {
      continue;
    }
    if (points[firstValidPointIndex].y < 0 ||
        points[firstValidPointIndex].y > 1) {
      continue;
    }
    path.moveTo(convertRelToAbs(QPointF(points[firstValidPointIndex].x,
                                        points[firstValidPointIndex].y)));
    break;
  }
  for (size_t i = firstValidPointIndex; i < points.size(); i++) {
    if (points[i].x < 0 || points[i].x > 1) {
      continue;
    }
    if (points[i].y < 0 || points[i].y > 1) {
      continue;
    }
    path.lineTo(convertRelToAbs(QPointF(points[i].x, points[i].y)));
  }

  return new GraphicsItemForQt(this, mScene.addPath(path, getPen(pen)));
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

GraphicsItem *GraphicsViewAdapterForQt::drawFilledRect(double x, double y,
                                                       double w, double h,
                                                       PenType pen,
                                                       FillTypes fill) {
  if (x < 0 || x > 1) {
    return nullptr;
  }
  if (y < 0 || y > 1) {
    return nullptr;
  }
  if (x + w > 1) {
    return nullptr;
  }
  if (y + h > 1) {
    return nullptr;
  }
  return new GraphicsItemForQt(
      this, mScene.addRect(QRectF(convertRelToAbs(QPointF(x, y)),
                                  convertRelToAbs(QSizeF(w, h))),
                           getPen(pen), getFill(fill)));
}

QFont GraphicsViewAdapterForQt::scaleFont() {
    // Follows the system font, but is never smaller than 11 pixels
    QFont font = QApplication::font();
    font.setPixelSize(qMax(11, qRound(0.85 * QFontInfo(font).pixelSize())));
    return font;
}

qreal GraphicsViewAdapterForQt::scaleLabelWidth() {
    // widest possible label
    return std::ceil(QFontMetricsF(scaleFont()).horizontalAdvance("+100")) + 2.0;
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Hide the labels of the scales which would overlap.
///
/// The labels have a fixed size in pixels while their distance depends on the
/// height of the panel. Starting in the middle (0 cent) and going outwards, a
/// label is shown only if there is enough space to the labels already shown.
/// This has to be called whenever a label is added or the panel is resized.
///////////////////////////////////////////////////////////////////////////////

void GraphicsViewAdapterForQt::updateScaleLabels() {
    const qreal scale = transform().m22();       // pixels per scene unit
    const qreal middle = 0.5 * mSceneRect.height();

    for (auto *labels : {&mLeftScaleLabels, &mRightScaleLabels}) {
        labels->removeAll(nullptr);              // labels deleted meanwhile
        std::stable_sort(labels->begin(), labels->end(),
                         [middle](const auto &a, const auto &b) {
            return std::abs(a->y() - middle) < std::abs(b->y() - middle);
        });

        QList<qreal> shown;
        for (const auto &label : std::as_const(*labels)) {
            // The bounding box contains some space above and below the digits
            const qreal needed = 0.85 * label->boundingRect().height();
            const qreal y = label->y() * scale;
            const bool fits = std::all_of(shown.cbegin(), shown.cend(),
                                          [=](qreal other) { return std::abs(y - other) >= needed; });
            label->setVisible(fits);
            if (fits) shown.append(y);
        }
    }
}

GraphicsItem *GraphicsViewAdapterForQt::drawText(double x, double y,
                                                 const std::string &text,
                                                 PenType pen,
                                                 TextStyle style) {
    if (x < -0.15 || x > 1.15 || y < 0.0 || y > 1.0) {
        return nullptr;
    }

    QGraphicsTextItem *textItem =
        mScene.addText(QString::fromStdString(text));
    QFont font = scaleFont();
    if (style == TEXT_HEADING) {
        font.setBold(true);
        font.setPixelSize(qRound(1.3 * font.pixelSize()));
    }
    textItem->setFont(font);
    textItem->setDefaultTextColor(getPen(pen).color());
    textItem->document()->setDocumentMargin(0);
    textItem->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);

    QPointF scenePos = convertRelToAbs(QPointF(x, y));
    QRectF br = textItem->boundingRect();

    // Distances in pixels, so that they are correct for every window size
    const qreal offsetY = -0.5 * br.height();
    textItem->setPos(scenePos);

    if (style == TEXT_CENTERED) {
        textItem->setTransform(QTransform::fromTranslate(-0.5 * br.width(), offsetY));
    } else if (style == TEXT_HEADING) {
        textItem->setTransform(QTransform::fromTranslate(-br.width(), offsetY));
    } else if (x < 0.0) {
        // Box width matching the font + true right alignment:
        const qreal boxWidthPx = scaleLabelWidth();
        textItem->setTextWidth(boxWidthPx);
        QTextOption opt = textItem->document()->defaultTextOption();
        opt.setAlignment(Qt::AlignRight);
        textItem->document()->setDefaultTextOption(opt);

        // The box ends at the tick mark, with a gap of 3px to the left:
        textItem->setTransform(QTransform::fromTranslate(-(boxWidthPx + 3.0), offsetY));
    } else {
        textItem->setTransform(QTransform::fromTranslate(3.0, offsetY));
    }

    // Labels of the scales on both sides of the panel must not overlap
    if (style == TEXT_AT_SCALE && (x < 0.0 || x > 1.0)) {
        (x < 0.0 ? mLeftScaleLabels : mRightScaleLabels).append(textItem);
        updateScaleLabels();
    }

    return new GraphicsItemForQt(this, textItem);
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QPen GraphicsViewAdapterForQt::getPen(PenType penType, bool cosmetic) {
  QPen pen;

  switch (penType) {
  case PEN_THIN_BLACK:
    pen = QPen(QBrush(Qt::black), 1);
    break;
  case PEN_MEDIUM_BLACK:
    pen = QPen(QBrush(Qt::black), 2);
    break;
  case PEN_THIN_VERY_LIGHT_GRAY:
    pen = QPen(QBrush(QColor(220, 220, 220)), 1);
    break;
  case PEN_THIN_LIGHT_GRAY:
    pen = QPen(QBrush(Qt::lightGray), 1);
    break;
  case PEN_MEDIUM_LIGHT_GRAY:
    pen = QPen(QBrush(Qt::lightGray), 2);
    break;
  case PEN_THIN_DARK_GRAY:
    pen = QPen(QBrush(Qt::darkGray), 1);
    break;
  case PEN_MEDIUM_DARK_GRAY:
    pen = QPen(QBrush(Qt::darkGray), 2);
    break;
  case PEN_MEDIUM_GRAY:
    pen = QPen(QBrush(Qt::gray), 2);
    break;
  case PEN_MEDIUM_DARK_GREEN:
    pen = QPen(QBrush(Qt::darkGreen), 2);
    break;
  case PEN_THIN_CYAN:
    pen = QPen(QBrush(Qt::cyan), 1);
    break;
  case PEN_MEDIUM_CYAN:
    pen = QPen(QBrush(Qt::cyan), 2);
    break;
  case PEN_MEDIUM_ORANGE:
    pen = QPen(QBrush(QColor(0xff, 0x66, 0)), 2);
    break;
  case PEN_MEDIUM_MAGENTA:
    pen = QPen(QBrush(QColor(0xff, 0, 0xff)), 2);
    break;
  case PEN_THIN_MAGENTA:
    pen = QPen(QBrush(QColor(0xff, 0, 0xff)), 1);
    break;
  case PEN_THIN_RED:
    pen = QPen(QBrush(Qt::red), 1);
    break;
  case PEN_MEDIUM_RED:
    pen = QPen(QBrush(Qt::red), 2);
    break;
  case PEN_THIN_BLUE:
    pen = QPen(QBrush(Qt::blue), 1);
    break;
  case PEN_THIN_TRANSPARENT:
    pen = QPen(QBrush(Qt::transparent), 1);
    break;
  }

  pen.setCosmetic(cosmetic);

  return pen;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QBrush GraphicsViewAdapterForQt::getFill(FillTypes fill) const {
  switch (fill) {
  case FILL_TRANSPARENT:
    return QBrush(Qt::transparent);
  case FILL_LIGHT_GRAY:
    return QBrush(Qt::lightGray);
  case FILL_RED:
    return QBrush(Qt::red);
  case FILL_ORANGE:
    return QBrush(QColor(255, 165, 0));
  case FILL_GREEN:
    return QBrush(Qt::green);
  case FILL_LIGHT_GREEN:
    return QBrush(QColor(200, 255, 200));
  case FILL_BLUE:
    return QBrush(Qt::blue);
  }

  return QBrush();
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QPointF GraphicsViewAdapterForQt::convertRelToAbs(const QPointF &p) const {
  return QPointF(p.x() * mSceneRect.width(), p.y() * mSceneRect.height());
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QSizeF GraphicsViewAdapterForQt::convertRelToAbs(const QSizeF &s) const {
  return QSizeF(s.width() * mSceneRect.width(),
                s.height() * mSceneRect.height());
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QLineF GraphicsViewAdapterForQt::convertRelToAbsLine(qreal x1, qreal y1,
                                                     qreal x2, qreal y2) const {
  return QLineF(x1 * mSceneRect.width(), y1 * mSceneRect.height(),
                x2 * mSceneRect.width(), y2 * mSceneRect.height());
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

QPointF GraphicsViewAdapterForQt::convertAbsToRel(const QPointF &p) const {
  return QPointF(p.x() / mSceneRect.width(), p.y() / mSceneRect.height());
}
