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
 * Entropy Piano Tuner. If not, see http://gnu.org.
 *****************************************************************************/

#include "autoscaledtokeyboardgraphicsview.h"
#include "../core/system/eptexception.h"
#include "keyboardgraphicsview.h"

AutoScaledToKeyboardGraphicsView::AutoScaledToKeyboardGraphicsView(QWidget *parent, DrawerBase *drawer)
    : GraphicsViewAdapterForQt(parent, drawer, QRectF()),
    mKeyboardGraphicsView(nullptr),
    mFollowKeyboard(true),
    mHighlightedKey(-1) {

    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
}

AutoScaledToKeyboardGraphicsView::~AutoScaledToKeyboardGraphicsView()
{

}

void AutoScaledToKeyboardGraphicsView::setKeyboard(KeyboardGraphicsView *keyboardgraphicsview) {
    mKeyboardGraphicsView = keyboardgraphicsview;
    mKeyboardGraphicsView->addAutoScaledGraphicsView(this);
    setSceneRect(mKeyboardGraphicsView->sceneRect());
}


void AutoScaledToKeyboardGraphicsView::highlightKey(int key) {
    mHighlightedKey = key;
    GraphicsItem *item = getGraphicItemByRole(ROLE_HIGHLIGHT);
    if (item) {
        delete item;
        item = nullptr;
    }
    if (key >= 0 && mFollowKeyboard) {
        int numberOfKeys = mKeyboardGraphicsView->getKeyboard()->getNumberOfKeys();
        float deltaX = 1.f / numberOfKeys;
        item = drawFilledRect(key * deltaX, 0, deltaX * 0.99f, 1, GraphicsViewAdapter::PEN_THIN_TRANSPARENT, GraphicsViewAdapter::FILL_LIGHT_GRAY);
        if (item) {
            // key is not out of range
            item->setZOrder(-1);
            item->setKeyIndexAndItemRole(key, ROLE_HIGHLIGHT);
        }
    }
    updateVisibleRect();
}

void AutoScaledToKeyboardGraphicsView::setFollowKeyboard(bool follow) {
    if (follow == mFollowKeyboard) { return; }
    mFollowKeyboard = follow;
    // draws or removes the marker and adjusts the visible section
    highlightKey(mHighlightedKey);
}

void AutoScaledToKeyboardGraphicsView::updateVisibleRect() {
    if (!mKeyboardGraphicsView) { return; }
    QRectF visibleRect(mFollowKeyboard ? mKeyboardGraphicsView->getVisibleContentsRect()
                                       : mSceneRect);
    scene()->setSceneRect(visibleRect);
    fitInView(visibleRect, Qt::IgnoreAspectRatio);
    updateScaleLabels();
}

void AutoScaledToKeyboardGraphicsView::showEvent(QShowEvent *event) {
    updateVisibleRect();

    QGraphicsView::showEvent(event);
}

void AutoScaledToKeyboardGraphicsView::resizeEvent(QResizeEvent *event) {
    updateVisibleRect();

    QGraphicsView::resizeEvent(event);
}
