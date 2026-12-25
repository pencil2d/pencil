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

#ifndef LAYERLISTWIDGET_H
#define LAYERLISTWIDGET_H

#include <functional>

#include <QListWidget>

/// Item role holding the layer id, unique within the list.
constexpr int kLayerIdRole = Qt::UserRole + 2;

/// List of layers that can be reordered and grouped by dragging.
/// The list never removes rows itself: drops are reported as ids and the owner
/// rebuilds the rows. While dragging, a mark shows where the layer will land.
class LayerListWidget : public QListWidget
{
public:
    explicit LayerListWidget(QWidget* parent = nullptr);

    // (sourceIds, targetId, intoGroup, aboveTarget)
    std::function<void(const QList<int>&, int, bool, bool)> onDrop;
    std::function<bool(int)> isGroupId;
    // Whether a drop on the target is allowed (targetId, intoGroup, aboveTarget).
    std::function<bool(int, bool, bool)> canDrop;

protected:
    QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override;
    QStringList mimeTypes() const override;
    void startDrag(Qt::DropActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    bool zoneAt(const QPoint& pos, int& targetId, bool& intoGroup, bool& above, QRect& rect) const;
    void clearMark();

    bool mMarkVisible = false;
    bool mMarkIntoGroup = false;
    bool mMarkAbove = false;
    QRect mMarkRect;
};

#endif // LAYERLISTWIDGET_H
