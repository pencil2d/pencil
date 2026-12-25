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
#ifndef LAYERGROUP_H
#define LAYERGROUP_H

#include <QList>
#include "layer.h"

/** Maximum number of levels in the layer tree, counting the root level as 1. */
constexpr int kMaxLayerGroupDepth = 8;

/**
 * A layer that only organizes other layers, like a folder.
 * It holds no keyframes; its children reference it through parentId().
 */
class LayerGroup : public Layer
{
    Q_DECLARE_TR_FUNCTIONS(LayerGroup)
public:
    explicit LayerGroup(int id);
    ~LayerGroup() override;

    QDomElement createDomElement(QDomDocument& doc) const override;
    void loadDomElement(const QDomElement& element, QString dataDirPath, ProgressCallback progressStep) override;

    void replaceKeyFrame(const KeyFrame* keyFrame) override;

    /** Opacity applied to the whole group when composited, in [0, 1]. */
    qreal opacity() const { return mOpacity; }
    void setOpacity(qreal opacity);

protected:
    Status saveKeyFrameFile(KeyFrame*, QString path) override;
    KeyFrame* createKeyFrame(int position) override;

private:
    qreal mOpacity = 1.0;
};

/**
 * Structural checks on a flat, ordered list of layers.
 * Children must appear after their parent in the list, and the list
 * must not contain cycles, orphans, non-group parents or depths above the limit.
 */
namespace LayerHierarchy
{
/** Returns the layer with the given id, or nullptr. */
Layer* findById(const QList<Layer*>& layers, int id);

/** Number of ancestors of the layer with the given id (0 for root layers). -1 if the chain is broken. */
int depthOf(const QList<Layer*>& layers, int id);

/** True if `id` is a (direct or indirect) child of `ancestorId`. */
bool isDescendantOf(const QList<Layer*>& layers, int id, int ancestorId);

/** True if the whole list satisfies every structural rule. */
bool isValid(const QList<Layer*>& layers);

/** Reorders the list so every subtree is a contiguous block, parents first. Parentage is unchanged. */
void reorder(QList<Layer*>& layers);

/**
 * Product of the opacities of all group ancestors of the layer.
 * This is the ceiling a layer can reach: each group caps everything inside it,
 * regardless of how many layers the group holds. Returns 1 for root layers.
 */
qreal ancestorOpacity(const QList<Layer*>& layers, int layerId);

/**
 * Effective opacity of a layer: its own value (in [0, 1]) scaled by the ancestor
 * ceiling. Its minimum is 0 and its maximum is ancestorOpacity().
 */
qreal effectiveOpacity(const QList<Layer*>& layers, int layerId, qreal ownOpacity);

/** Ids of the layer and all of its descendants. */
QList<int> subtreeIds(const QList<Layer*>& layers, int id);

/** Filter modes. Values >= 0 are Layer::LAYER_TYPE values, showing that type. */
constexpr int kFilterAll = -1;
constexpr int kFilterSelectedGroup = -2;

/**
 * True if the layer passes the filter. With kFilterSelectedGroup only the group in focus
 * and its contents pass; that group is `current` if it is a group, else the group holding it.
 * A group passes a type filter when it contains a layer of that type.
 * Used by both the layer list and the Isolate option on the canvas.
 */
bool passesFilter(const QList<Layer*>& layers, const Layer* layer, int mode, const Layer* current);

/** Largest number of levels below the layer (0 when it has no children). */
int subtreeHeight(const QList<Layer*>& layers, int id);

/**
 * Makes the layer the last child of groupId.
 * @return false if the layer or group is missing, groupId is not a group, the move
 *         would create a cycle, or the result would exceed the level limit.
 */
bool moveIntoGroup(QList<Layer*>& layers, int layerId, int groupId);

/**
 * Places the layer directly above (above = true) or below the target, as its sibling
 * (same parent as the target). @return false if the move is not allowed.
 */
bool placeNextTo(QList<Layer*>& layers, int layerId, int targetId, bool above);

/**
 * Puts several layers that share the same parent into an existing group, which takes
 * their place in the list. Relative order is kept. @return false if not allowed.
 */
bool groupMany(QList<Layer*>& layers, const QList<int>& layerIds, int groupId);

/**
 * Moves several layers into a group as its last children, keeping their relative order.
 * Validates everything before changing anything. @return false if any move is not allowed.
 */
bool moveManyIntoGroup(QList<Layer*>& layers, const QList<int>& layerIds, int groupId);

/**
 * Places several layers next to a target, keeping their relative order.
 * Validates everything before changing anything. @return false if any move is not allowed.
 */
bool placeManyNextTo(QList<Layer*>& layers, const QList<int>& layerIds, int targetId, bool above);

/**
 * True if the layer, with all its children, can swap places with its adjacent sibling
 * (same parent) in the given direction: +1 is up (higher index), -1 is down.
 * A layer never leaves its group or enters another one.
 */
bool canMoveBlock(const QList<Layer*>& layers, int layerId, int direction);

/** Swaps the layer's block (layer plus children) with its adjacent sibling block. */
bool moveBlock(QList<Layer*>& layers, int layerId, int direction);

/** Moves the layer to its grandparent level. @return false if it is already at the root. */
bool moveOutOfGroup(QList<Layer*>& layers, int layerId);

/**
 * Removes a group container and moves its children up one level.
 * @return the removed group, which the caller owns and must delete, or nullptr.
 */
Layer* ungroup(QList<Layer*>& layers, int groupId);

/**
 * Repairs a list loaded from disk: orphans, cycles, non-group parents,
 * too-deep nesting and children listed before their parent are moved to the root.
 * @return number of layers that were reparented.
 */
int repair(QList<Layer*>& layers);
}

#endif
