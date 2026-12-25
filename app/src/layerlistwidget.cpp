/*

Vibe2D - Traditional Animation Software

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "layerlistwidget.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QPainter>
#include <QPaintEvent>

namespace
{
const char* const kLayerListMime = "application/x-pencil2d-dialog-layer-id";
}

LayerListWidget::LayerListWidget(QWidget* parent) : QListWidget(parent)
{
    setDragEnabled(true);
    setAcceptDrops(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
}

QMimeData* LayerListWidget::mimeData(const QList<QListWidgetItem*>& items) const
{
    if (items.isEmpty()) {
        return nullptr;
    }
    QStringList ids;
    for (const QListWidgetItem* item : items) {
        ids << QString::number(item->data(kLayerIdRole).toInt());
    }
    auto* data = new QMimeData;
    data->setData(QString::fromLatin1(kLayerListMime), ids.join(QLatin1Char(',')).toUtf8());
    return data;
}

QStringList LayerListWidget::mimeTypes() const
{
    return {QString::fromLatin1(kLayerListMime)};
}

void LayerListWidget::startDrag(Qt::DropActions)
{
    // The owner rebuilds the rows after a drop, so Qt must not remove anything.
    // Rows that cannot be dragged (the camera) are left out.
    QList<QListWidgetItem*> dragged;
    for (QListWidgetItem* item : selectedItems()) {
        if (item->flags() & Qt::ItemIsDragEnabled) {
            dragged << item;
        }
    }
    if (dragged.isEmpty()) {
        return;
    }
    auto* drag = new QDrag(this);
    drag->setMimeData(mimeData(dragged));
    drag->exec(Qt::MoveAction);
    clearMark();
}

void LayerListWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasFormat(QString::fromLatin1(kLayerListMime))) {
        event->acceptProposedAction();
    }
}

void LayerListWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (!event->mimeData()->hasFormat(QString::fromLatin1(kLayerListMime))) {
        return;
    }
    event->acceptProposedAction();

    int targetId = 0;
    bool intoGroup = false;
    bool above = false;
    QRect rect;
    if (zoneAt(event->position().toPoint(), targetId, intoGroup, above, rect)
        && (!canDrop || canDrop(targetId, intoGroup, above))) {
        mMarkVisible = true;
        mMarkRect = rect;
        mMarkIntoGroup = intoGroup;
        mMarkAbove = above;
    } else {
        mMarkVisible = false;
    }
    viewport()->update();
}

void LayerListWidget::dragLeaveEvent(QDragLeaveEvent*)
{
    clearMark();
}

void LayerListWidget::dropEvent(QDropEvent* event)
{
    clearMark();
    if (!event->mimeData()->hasFormat(QString::fromLatin1(kLayerListMime)) || !onDrop) {
        return;
    }

    QList<int> sourceIds;
    const QString text = QString::fromUtf8(event->mimeData()->data(QString::fromLatin1(kLayerListMime)));
    for (const QString& part : text.split(QLatin1Char(','))) {
        sourceIds << part.toInt();
    }

    int targetId = 0;
    bool intoGroup = false;
    bool above = false;
    QRect rect;
    if (!zoneAt(event->position().toPoint(), targetId, intoGroup, above, rect)) {
        return;
    }
    if (canDrop && !canDrop(targetId, intoGroup, above)) {
        return;
    }

    event->acceptProposedAction();
    onDrop(sourceIds, targetId, intoGroup, above);
}

void LayerListWidget::paintEvent(QPaintEvent* event)
{
    QListWidget::paintEvent(event);
    if (!mMarkVisible) {
        return;
    }

    // The mark shows where the dragged layer will land: a bar between rows,
    // or a frame around a group it will join.
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor accent = palette().color(QPalette::Highlight);
    if (mMarkIntoGroup) {
        QColor fill = accent;
        fill.setAlpha(55);
        painter.setPen(QPen(accent, 2));
        painter.setBrush(fill);
        painter.drawRoundedRect(mMarkRect.adjusted(2, 2, -2, -2), 4, 4);
    } else {
        const int y = mMarkAbove ? mMarkRect.top() : mMarkRect.bottom();
        painter.setPen(Qt::NoPen);
        painter.setBrush(accent);
        painter.drawRoundedRect(QRect(mMarkRect.left() + 4, y - 2, mMarkRect.width() - 8, 4), 2, 2);
    }
}

void LayerListWidget::clearMark()
{
    if (mMarkVisible) {
        mMarkVisible = false;
        viewport()->update();
    }
}

bool LayerListWidget::zoneAt(const QPoint& pos, int& targetId, bool& intoGroup, bool& above, QRect& rect) const
{
    QListWidgetItem* item = itemAt(pos);
    if (item == nullptr) {
        return false;
    }

    targetId = item->data(kLayerIdRole).toInt();
    rect = visualItemRect(item);
    const int y = pos.y() - rect.top();
    // The middle of a group row means "inside"; the upper or lower half means "beside".
    const bool middle = y > rect.height() / 4 && y < rect.height() * 3 / 4;
    intoGroup = middle && isGroupId && isGroupId(targetId);
    above = y < rect.height() / 2;
    return true;
}
