/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/
#include "layergroup.h"

#include <algorithm>
#include <functional>
#include <QDebug>
#include <QSet>

LayerGroup::LayerGroup(int id) : Layer(id, Layer::GROUP)
{
    setName(tr("Group"));
}

LayerGroup::~LayerGroup()
{
}

void LayerGroup::setOpacity(qreal opacity)
{
    mOpacity = qBound(0.0, opacity, 1.0);
}

QDomElement LayerGroup::createDomElement(QDomDocument& doc) const
{
    QDomElement tag = createBaseDomElement(doc);
    tag.setAttribute("opacity", mOpacity);
    return tag;
}

void LayerGroup::loadDomElement(const QDomElement& element, QString dataDirPath, ProgressCallback progressStep)
{
    Q_UNUSED(dataDirPath);
    Q_UNUSED(progressStep);
    loadBaseDomElement(element);
    setOpacity(element.attribute("opacity", "1").toDouble());
}

void LayerGroup::replaceKeyFrame(const KeyFrame* keyFrame)
{
    Q_UNUSED(keyFrame);
}

Status LayerGroup::saveKeyFrameFile(KeyFrame*, QString)
{
    // Groups have no keyframes, so there is nothing to write.
    return Status::SAFE;
}

KeyFrame* LayerGroup::createKeyFrame(int position)
{
    Q_UNUSED(position);
    return nullptr;
}

namespace LayerHierarchy
{

Layer* findById(const QList<Layer*>& layers, int id)
{
    for (Layer* layer : layers)
    {
        if (layer->id() == id)
        {
            return layer;
        }
    }
    return nullptr;
}

int depthOf(const QList<Layer*>& layers, int id)
{
    int depth = 0;
    QSet<int> visited;
    Layer* current = findById(layers, id);
    while (current != nullptr && current->parentId() != 0)
    {
        if (visited.contains(current->id()))
        {
            return -1; // cycle
        }
        visited.insert(current->id());

        current = findById(layers, current->parentId());
        if (current == nullptr)
        {
            return -1; // orphan
        }
        depth++;
    }
    return depth;
}

bool isDescendantOf(const QList<Layer*>& layers, int id, int ancestorId)
{
    QSet<int> visited;
    Layer* current = findById(layers, id);
    while (current != nullptr && current->parentId() != 0)
    {
        if (visited.contains(current->id()))
        {
            return false;
        }
        visited.insert(current->id());

        if (current->parentId() == ancestorId)
        {
            return true;
        }
        current = findById(layers, current->parentId());
    }
    return false;
}

bool isValid(const QList<Layer*>& layers)
{
    for (int index = 0; index < layers.size(); ++index)
    {
        const Layer* layer = layers.at(index);
        if (layer->parentId() == 0)
        {
            continue;
        }

        if (layer->parentId() == layer->id())
        {
            return false; // self-parent
        }

        const int parentIndex = [&]() {
            for (int i = 0; i < layers.size(); ++i)
            {
                if (layers.at(i)->id() == layer->parentId()) { return i; }
            }
            return -1;
        }();

        if (parentIndex < 0) { return false; } // orphan
        if (layers.at(parentIndex)->type() != Layer::GROUP) { return false; }
        if (parentIndex > index) { return false; } // parent must come first

        const int depth = depthOf(layers, layer->id());
        if (depth < 0 || depth + 1 > kMaxLayerGroupDepth) { return false; }

        // Contiguity: every layer between the parent and this child must be
        // a descendant of the same parent, so each subtree is one block.
        for (int between = parentIndex + 1; between < index; ++between)
        {
            if (!isDescendantOf(layers, layers.at(between)->id(), layer->parentId())) { return false; }
        }
    }
    return true;
}

int repair(QList<Layer*>& layers)
{
    int reparented = 0;

    for (Layer* layer : layers)
    {
        if (layer->parentId() == 0)
        {
            continue;
        }

        bool broken = false;
        if (layer->parentId() == layer->id())
        {
            broken = true;
        }
        else
        {
            Layer* parent = findById(layers, layer->parentId());
            if (parent == nullptr || parent->type() != Layer::GROUP)
            {
                broken = true;
            }
            else
            {
                const int parentIndex = layers.indexOf(parent);
                const int childIndex = layers.indexOf(layer);
                if (parentIndex > childIndex || depthOf(layers, layer->id()) < 0)
                {
                    broken = true;
                }
            }
        }

        if (!broken && depthOf(layers, layer->id()) + 1 > kMaxLayerGroupDepth)
        {
            broken = true;
        }

        if (broken)
        {
            qWarning() << "[LayerHierarchy] layer" << layer->id()
                       << "had an invalid parent" << layer->parentId() << "- moved to root";
            layer->setParentId(0);
            reparented++;
        }
    }

    reorder(layers);
    return reparented;
}

void reorder(QList<Layer*>& layers)
{
    // A depth-first walk emits each parent followed by its children (in their
    // original relative order), so every subtree becomes a contiguous block.
    const QList<Layer*> original = layers;
    QList<Layer*> ordered;
    ordered.reserve(original.size());

    std::function<void(int)> appendChildren = [&](int parentId) {
        for (Layer* layer : original)
        {
            if (layer->parentId() == parentId)
            {
                ordered.append(layer);
                if (layer->type() == Layer::GROUP)
                {
                    appendChildren(layer->id());
                }
            }
        }
    };
    appendChildren(0);

    // Defensive: anything not reached (only possible on an invalid list) is kept at the end.
    for (Layer* layer : original)
    {
        if (!ordered.contains(layer)) { ordered.append(layer); }
    }
    layers = ordered;
}

qreal ancestorOpacity(const QList<Layer*>& layers, int layerId)
{
    qreal opacity = 1.0;
    QSet<int> visited;
    const Layer* current = findById(layers, layerId);
    while (current != nullptr && current->parentId() != 0)
    {
        if (visited.contains(current->id()))
        {
            break; // invalid list; stop instead of looping forever
        }
        visited.insert(current->id());

        const Layer* parent = findById(layers, current->parentId());
        if (parent == nullptr)
        {
            break;
        }
        if (parent->type() == Layer::GROUP)
        {
            opacity *= static_cast<const LayerGroup*>(parent)->opacity();
        }
        current = parent;
    }
    return opacity;
}

qreal effectiveOpacity(const QList<Layer*>& layers, int layerId, qreal ownOpacity)
{
    return qBound(0.0, ownOpacity, 1.0) * ancestorOpacity(layers, layerId);
}

QList<int> subtreeIds(const QList<Layer*>& layers, int id)
{
    QList<int> ids{id};
    bool grew = true;
    while (grew)
    {
        grew = false;
        for (const Layer* layer : layers)
        {
            if (!ids.contains(layer->id()) && ids.contains(layer->parentId()))
            {
                ids.append(layer->id());
                grew = true;
            }
        }
    }
    return ids;
}

bool passesFilter(const QList<Layer*>& layers, const Layer* layer, int mode, const Layer* current)
{
    if (mode == kFilterAll)
    {
        return true;
    }

    if (mode == kFilterSelectedGroup)
    {
        // The group in focus is the current layer if it is a group, otherwise the group holding it.
        if (current == nullptr)
        {
            return false;
        }
        const int root = current->type() == Layer::GROUP ? current->id() : current->parentId();
        return root != 0 && subtreeIds(layers, root).contains(layer->id());
    }

    if (static_cast<int>(layer->type()) == mode)
    {
        return true;
    }

    // A group stays visible when a layer of the wanted type is inside it, so children keep their context.
    if (layer->type() == Layer::GROUP)
    {
        for (int id : subtreeIds(layers, layer->id()))
        {
            const Layer* child = findById(layers, id);
            if (child != nullptr && child != layer && static_cast<int>(child->type()) == mode)
            {
                return true;
            }
        }
    }
    return false;
}

int subtreeHeight(const QList<Layer*>& layers, int id)
{
    const int base = depthOf(layers, id);
    if (base < 0)
    {
        return 0;
    }

    int height = 0;
    for (int descendant : subtreeIds(layers, id))
    {
        const int depth = depthOf(layers, descendant);
        if (depth >= 0)
        {
            height = qMax(height, depth - base);
        }
    }
    return height;
}

bool moveIntoGroup(QList<Layer*>& layers, int layerId, int groupId)
{
    Layer* layer = findById(layers, layerId);
    Layer* group = findById(layers, groupId);
    if (layer == nullptr || group == nullptr || group->type() != Layer::GROUP || layerId == groupId)
    {
        return false;
    }
    if (layer->parentId() == groupId)
    {
        return true; // already there
    }
    // A group cannot move into one of its own descendants.
    if (isDescendantOf(layers, groupId, layerId))
    {
        return false;
    }

    // The deepest descendant of the moved layer must still fit within the level limit.
    const int newDepth = depthOf(layers, groupId) + 1;
    const int height = subtreeHeight(layers, layerId);
    if (newDepth + height + 1 > kMaxLayerGroupDepth)
    {
        return false;
    }

    layer->setParentId(groupId);
    reorder(layers);
    return true;
}

bool placeNextTo(QList<Layer*>& layers, int layerId, int targetId, bool above)
{
    Layer* layer = findById(layers, layerId);
    Layer* target = findById(layers, targetId);
    if (layer == nullptr || target == nullptr || layerId == targetId)
    {
        return false;
    }

    // The new parent is the target's parent. It must not be the layer itself or one of its descendants.
    const int newParent = target->parentId();
    if (newParent == layerId || (newParent != 0 && isDescendantOf(layers, newParent, layerId)))
    {
        return false;
    }

    const int newDepth = newParent == 0 ? 0 : depthOf(layers, newParent) + 1;
    if (newDepth + subtreeHeight(layers, layerId) + 1 > kMaxLayerGroupDepth)
    {
        return false;
    }

    // Higher index is drawn higher in the panel, so "above" means a higher index.
    layers.removeOne(layer);
    const int targetIndex = layers.indexOf(target);
    layers.insert(above ? targetIndex + 1 : targetIndex, layer);
    layer->setParentId(newParent);
    reorder(layers);
    return true;
}

namespace
{
// Layers sorted by their position in the list, so multi-moves keep their order.
QList<int> sortedByListOrder(const QList<Layer*>& layers, const QList<int>& ids)
{
    QList<int> sorted = ids;
    std::sort(sorted.begin(), sorted.end(), [&](int a, int b) {
        return layers.indexOf(findById(layers, a)) < layers.indexOf(findById(layers, b));
    });
    return sorted;
}
}

bool groupMany(QList<Layer*>& layers, const QList<int>& layerIds, int groupId)
{
    Layer* group = findById(layers, groupId);
    if (group == nullptr || group->type() != Layer::GROUP || layerIds.isEmpty())
    {
        return false;
    }

    int sharedParent = -1;
    int maxHeight = 0;
    for (int id : layerIds)
    {
        Layer* layer = findById(layers, id);
        if (layer == nullptr || id == groupId || isDescendantOf(layers, groupId, id))
        {
            return false;
        }
        if (sharedParent == -1) { sharedParent = layer->parentId(); }
        if (layer->parentId() != sharedParent) { return false; }
        maxHeight = qMax(maxHeight, subtreeHeight(layers, id));
    }

    // The group takes the place of the first selected layer, under the shared parent.
    const int newDepth = sharedParent == 0 ? 0 : depthOf(layers, sharedParent) + 1;
    if (newDepth + maxHeight + 1 + 1 > kMaxLayerGroupDepth)
    {
        return false;
    }

    const QList<int> ordered = sortedByListOrder(layers, layerIds);
    const int firstIndex = layers.indexOf(findById(layers, ordered.first()));

    layers.removeOne(group);
    layers.insert(firstIndex, group);
    group->setParentId(sharedParent);
    for (int id : ordered)
    {
        findById(layers, id)->setParentId(groupId);
    }
    reorder(layers);
    return true;
}

bool moveManyIntoGroup(QList<Layer*>& layers, const QList<int>& layerIds, int groupId)
{
    Layer* group = findById(layers, groupId);
    if (group == nullptr || group->type() != Layer::GROUP || layerIds.isEmpty())
    {
        return false;
    }

    const int newDepth = depthOf(layers, groupId) + 1;
    for (int id : layerIds)
    {
        if (findById(layers, id) == nullptr || id == groupId || isDescendantOf(layers, groupId, id))
        {
            return false;
        }
        if (newDepth + subtreeHeight(layers, id) + 1 > kMaxLayerGroupDepth)
        {
            return false;
        }
    }

    for (int id : sortedByListOrder(layers, layerIds))
    {
        findById(layers, id)->setParentId(groupId);
    }
    reorder(layers);
    return true;
}

bool placeManyNextTo(QList<Layer*>& layers, const QList<int>& layerIds, int targetId, bool above)
{
    Layer* target = findById(layers, targetId);
    if (target == nullptr || layerIds.isEmpty() || layerIds.contains(targetId))
    {
        return false;
    }

    const int newParent = target->parentId();
    const int newDepth = newParent == 0 ? 0 : depthOf(layers, newParent) + 1;
    for (int id : layerIds)
    {
        if (findById(layers, id) == nullptr)
        {
            return false;
        }
        if (newParent == id || (newParent != 0 && isDescendantOf(layers, newParent, id)))
        {
            return false;
        }
        if (newDepth + subtreeHeight(layers, id) + 1 > kMaxLayerGroupDepth)
        {
            return false;
        }
    }

    // Each layer is inserted next to the target, so the processing order decides the
    // final order: above processes last-to-first, below processes first-to-last.
    QList<int> ordered = sortedByListOrder(layers, layerIds);
    if (above)
    {
        std::reverse(ordered.begin(), ordered.end());
    }
    for (int id : ordered)
    {
        placeNextTo(layers, id, targetId, above);
    }
    return true;
}

bool moveOutOfGroup(QList<Layer*>& layers, int layerId)
{
    Layer* layer = findById(layers, layerId);
    if (layer == nullptr || layer->parentId() == 0)
    {
        return false;
    }
    const Layer* parent = findById(layers, layer->parentId());
    if (parent == nullptr)
    {
        return false;
    }

    layer->setParentId(parent->parentId());
    reorder(layers);
    return true;
}

namespace
{
// Finds the block to swap with: the adjacent sibling (same parent) in the given direction.
// Returns the sibling id, or -1 if there is none. Camera at the bottom never moves.
int adjacentSiblingId(const QList<Layer*>& layers, int id, int direction)
{
    const Layer* layer = findById(layers, id);
    if (layer == nullptr) return -1;

    QList<int> siblings;
    for (const Layer* other : layers)
    {
        if (other->parentId() == layer->parentId()) siblings << other->id();
    }
    const int pos = siblings.indexOf(id);
    const int target = pos + direction;
    return (pos >= 0 && target >= 0 && target < siblings.size()) ? siblings.at(target) : -1;
}

int indexOfId(const QList<Layer*>& layers, int id)
{
    for (int i = 0; i < layers.size(); ++i)
    {
        if (layers.at(i)->id() == id) return i;
    }
    return -1;
}
}

bool canMoveBlock(const QList<Layer*>& layers, int layerId, int direction)
{
    if (direction != 1 && direction != -1) return false;
    if (indexOfId(layers, layerId) < 0) return false;
    const int neighbourId = adjacentSiblingId(layers, layerId, direction);
    if (neighbourId < 0) return false;

    // The bottom camera layer must stay where it is.
    if (!layers.isEmpty() && layers.first()->type() == Layer::CAMERA)
    {
        const int bottomId = layers.first()->id();
        if (bottomId == layerId || bottomId == neighbourId) return false;
    }
    return true;
}

bool moveBlock(QList<Layer*>& layers, int layerId, int direction)
{
    if (!canMoveBlock(layers, layerId, direction)) return false;

    const int neighbourId = adjacentSiblingId(layers, layerId, direction);
    // Blocks are contiguous, so each one is a run of the list starting at its index.
    const QList<int> movedIds = subtreeIds(layers, layerId);
    const QList<int> neighbourIds = subtreeIds(layers, neighbourId);
    const int movedStart = indexOfId(layers, layerId);
    const int neighbourStart = indexOfId(layers, neighbourId);

    // "first" is the block that sits lower in the list after the swap.
    const bool movedIsFirst = direction > 0;
    const QList<int>& firstIds = movedIsFirst ? movedIds : neighbourIds;
    const QList<int>& secondIds = movedIsFirst ? neighbourIds : movedIds;
    const int start = qMin(movedStart, neighbourStart);

    QList<Layer*> region;
    for (int id : secondIds + firstIds)
    {
        region << findById(layers, id);
    }
    if (region.contains(nullptr)) return false;

    // Only the two blocks are rewritten; they stay adjacent, so nothing else moves.
    for (int i = 0; i < region.size(); ++i)
    {
        layers[start + i] = region.at(i);
    }
    return LayerHierarchy::isValid(layers);
}

Layer* ungroup(QList<Layer*>& layers, int groupId)
{
    Layer* group = findById(layers, groupId);
    if (group == nullptr || group->type() != Layer::GROUP)
    {
        return nullptr;
    }

    for (Layer* layer : layers)
    {
        if (layer->parentId() == groupId)
        {
            layer->setParentId(group->parentId());
        }
    }
    layers.removeOne(group);
    reorder(layers);
    return group;
}

}
