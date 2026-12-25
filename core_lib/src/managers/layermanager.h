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

#ifndef LAYER_MANAGER_H
#define LAYER_MANAGER_H

#include "basemanager.h"
#include "layer.h"

class LayerBitmap;
class LayerGroup;
class LayerVector;
class LayerCamera;
class LayerSound;


class LayerManager : public BaseManager
{
    Q_OBJECT

public:
    explicit LayerManager(Editor* editor);
    ~LayerManager() override;
    bool init() override;
    Status load(Object*) override;
    Status save(Object*) override;

    // Layer Management
    Layer* currentLayer();
    Layer* currentLayer(int offset);
    Layer* getLayer(int index);
    LayerCamera* getCameraLayerBelow(int layerIndex) const;
    Layer* findLayerByName(QString sName, Layer::LAYER_TYPE type = Layer::UNDEFINED);
    Layer* findLayerById(int layerId) const;
    Layer* getLastCameraLayer();
    int    currentLayerIndex();
    void   setCurrentLayer(int nIndex);
    void   setCurrentLayer(Layer* layer);
    int    count();

    bool canDeleteLayer(int index) const;
    Status deleteLayer(int index);

    /** Wraps the layer in a new group placed at its position. Returns the group, or nullptr on failure. */
    LayerGroup* groupLayer(int layerId, const QString& name);
    /** Moves a layer into a group (as its last child). Returns false if the move is not allowed. */
    bool moveLayerIntoGroup(int layerId, int groupId);
    /** Moves a layer one level up. Returns false if it is already at the root. */
    bool moveLayerOutOfGroup(int layerId);
    /** Moves a layer (or group with its children) one step up (+1) or down (-1) among its siblings. */
    bool canMoveLayerBlock(int layerId, int direction);
    bool moveLayerBlock(int layerId, int direction);
    /**
     * Drag and drop in the layers panel.
     * into = true moves the layer inside the target group; otherwise it is placed
     * directly above or below the target as a sibling.
     */
    bool dropLayer(int srcLayerId, int targetLayerId, bool into, bool above);
    /** Same as dropLayer, for several layers at once. */
    bool dropLayers(const QList<int>& srcLayerIds, int targetLayerId, bool into, bool above);

    /** Layers selected in the layers panel (may be more than the current one). */
    void setSelectedLayerIds(const QList<int>& layerIds) { mSelectedLayerIds = layerIds; }
    QList<int> selectedLayerIds() const { return mSelectedLayerIds; }
    /** Wraps several layers, which must share a parent, in one new group. */
    LayerGroup* groupLayers(const QList<int>& layerIds, const QString& name);
    /** Removes a group container and lifts its children one level. */
    bool ungroupLayer(int groupId);
    /** Index of the layer with this id, or -1. */
    int indexOfLayerId(int layerId);

private:
    QList<int> mSelectedLayerIds;

    Status deleteGroupWithChildren(int index);
    /** Selects the layer with layerId if it still exists, otherwise the clamped fallback index. */
    void keepCurrentLayer(int layerId, int fallbackIndex);

public:
    Status renameLayer(Layer*, const QString& newName);
    void notifyLayerChanged(Layer*);

    void gotoNextLayer();
    void gotoPreviouslayer();

    /** Returns a new Layer with the given LAYER_TYPE */
    Layer* createLayer(Layer::LAYER_TYPE type, const QString& strLayerName);
    LayerBitmap* createBitmapLayer(const QString& strLayerName);
    LayerGroup* createGroupLayer(const QString& strLayerName);
    LayerVector* createVectorLayer(const QString& strLayerName);
    LayerCamera* createCameraLayer(const QString& strLayerName);
    LayerSound*  createSoundLayer(const QString& strLayerName);

    // KeyFrame Management
    int lastFrameAtFrame(int frameIndex);
    int firstKeyFrameIndex();

    int animationLength(bool includeSounds = true);

    /** This should be emitted whenever the animation length frames, eg. adding, removing, duplicating */
    void notifyAnimationLengthChanged();

    QString nameSuggestLayer(const QString& name);
    int getLastLayerIndex() { return count() - 1; }

signals:
    void currentLayerWillChange(int index);
    void currentLayerChanged(int index);
    void layerCountChanged(int count);
    void animationLengthChanged(int length);
    void layerDeleted(int index);

private:
    int getIndex(Layer*) const;

    int mLastCameraLayerIdx = 0;
};

#endif
