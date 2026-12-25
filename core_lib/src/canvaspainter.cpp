/*

Vibe2D - Traditional Animation Software
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/

#include "canvaspainter.h"

#include <QtMath>

#include "object.h"
#include "layerbitmap.h"
#include "layervector.h"
#include "layercamera.h"
#include "layergroup.h"
#include "bitmapimage.h"
#include "tile.h"
#include "tiledbuffer.h"
#include "vectorimage.h"

#include "painterutils.h"
#include "blendcompositor.h"

CanvasPainter::CanvasPainter(QPixmap& canvas) : mCanvas(canvas)
{
    reset();
}

CanvasPainter::~CanvasPainter()
{
}

void CanvasPainter::reset()
{
    mPostLayersPixmap = QPixmap(mCanvas.size());
    mPreLayersPixmap = QPixmap(mCanvas.size());
    mCurrentLayerPixmap = QPixmap(mCanvas.size());
    mOnionSkinPixmap = QPixmap(mCanvas.size());
    mPreLayersPixmap.fill(Qt::transparent);
    mCanvas.fill(Qt::transparent);
    mCurrentLayerPixmap.fill(Qt::transparent);
    mPostLayersPixmap.fill(Qt::transparent);
    mOnionSkinPixmap.fill(Qt::transparent);
    mCurrentLayerPixmap.setDevicePixelRatio(mCanvas.devicePixelRatioF());
    mPreLayersPixmap.setDevicePixelRatio(mCanvas.devicePixelRatioF());
    mPostLayersPixmap.setDevicePixelRatio(mCanvas.devicePixelRatioF());
    mOnionSkinPixmap.setDevicePixelRatio(mCanvas.devicePixelRatioF());
}

void CanvasPainter::setViewTransform(const QTransform view, const QTransform viewInverse)
{
    if (mViewTransform != view || mViewInverse != viewInverse) {
        mViewTransform = view;
        mViewInverse = viewInverse;
    }
}

void CanvasPainter::setTransformedSelection(QRect selection, QTransform transform)
{
    // Make sure that the selection is not empty
    if (selection.width() > 0 && selection.height() > 0)
    {
        mSelection = selection;
        mSelectionTransform = transform;
        mRenderTransform = true;
    }
    else
    {
        // Otherwise we shouldn't be in transformation mode
        ignoreTransformedSelection();
    }
}

void CanvasPainter::ignoreTransformedSelection()
{
    mRenderTransform = false;
    mSelectionTransform.reset();
    mSelection = QRect();
}

bool CanvasPainter::usesBlendModes() const
{
    if (mObject == nullptr)
    {
        return false;
    }
    for (const Layer* layer : mObject->layerList())
    {
        if (layer->blendMode() != Layer::BLEND_NORMAL)
        {
            return true;
        }
    }
    return false;
}

void CanvasPainter::paintSinglePass(QPainter& mainPainter, const QRect& blitRect)
{
    // The cached pre and post pixmaps are transparent. A blend mode on a layer above the current
    // one would then mix with nothing, so the cache is skipped while blend modes are in use.
    mPreLayersPixmapCacheValid = false;
    mPostLayersPixmapCacheValid = false;

    paintCanvasBackground(mainPainter);
    mainPainter.setWorldMatrixEnabled(true);
    renderPreLayers(mainPainter, blitRect);
    paintActiveBlock(mainPainter, blitRect);
    renderPostLayers(mainPainter, blitRect);
    mainPainter.setWorldMatrixEnabled(true);
    mainPainter.setOpacity(1.0);
}

void CanvasPainter::paintCached(const QRect& blitRect)
{
    if (usesBlendModes())
    {
        QPainter mainPainter;
        initializePainter(mainPainter, mCanvas, blitRect);
        paintSinglePass(mainPainter, blitRect);
        mainPainter.end();
        return;
    }

    if (!mPreLayersPixmapCacheValid)
    {
        QPainter preLayerPainter;
        initializePainter(preLayerPainter, mPreLayersPixmap, blitRect);
        renderPreLayers(preLayerPainter, blitRect);
        preLayerPainter.end();
        mPreLayersPixmapCacheValid = true;
    }

    QPainter mainPainter;
    initializePainter(mainPainter, mCanvas, blitRect);
    paintCanvasBackground(mainPainter);
    mainPainter.setWorldMatrixEnabled(false);
    mainPainter.drawPixmap(mPointZero, mPreLayersPixmap);
    mainPainter.setWorldMatrixEnabled(true);

    paintActiveBlock(mainPainter, blitRect);

    if (!mPostLayersPixmapCacheValid)
    {
        QPainter postLayerPainter;
        initializePainter(postLayerPainter, mPostLayersPixmap, blitRect);
        renderPostLayers(postLayerPainter, blitRect);
        postLayerPainter.end();
        mPostLayersPixmapCacheValid = true;
    }

    mainPainter.setWorldMatrixEnabled(false);
    mainPainter.drawPixmap(mPointZero, mPostLayersPixmap);
    mainPainter.setWorldMatrixEnabled(true);
}

void CanvasPainter::resetLayerCache()
{
    mPreLayersPixmapCacheValid = false;
    mPostLayersPixmapCacheValid = false;
}

void CanvasPainter::initializePainter(QPainter& painter, QPaintDevice& device, const QRect& blitRect)
{
    painter.begin(&device);

    // Only draw inside the clipped rectangle
    painter.setClipRect(blitRect);

    // Clear the area that's about to be painted again, to avoid painting on top of existing pixels
    // causing artifacts.
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillRect(blitRect, Qt::transparent);

    // Surface has been cleared and is ready to be painted on
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setWorldMatrixEnabled(true);
    painter.setWorldTransform(mViewTransform);
}

void CanvasPainter::renderPreLayers(QPainter& painter, const QRect& blitRect)
{
    int blockStart = 0;
    int blockEnd = 0;
    currentBlockRange(blockStart, blockEnd);

    if (mOptions.eLayerVisibility != LayerVisibility::CURRENTONLY || mObject->getLayer(mCurrentLayerIndex)->type() == Layer::CAMERA)
    {
        paintCurrentFrame(painter, blitRect, 0, blockStart - 1);
    }

    paintOnionSkin(painter, blitRect);
    painter.setOpacity(1.0);
}

void CanvasPainter::renderPostLayers(QPainter& painter, const QRect& blitRect)
{
    int blockStart = 0;
    int blockEnd = 0;
    currentBlockRange(blockStart, blockEnd);

    if (mOptions.eLayerVisibility != LayerVisibility::CURRENTONLY || mObject->getLayer(mCurrentLayerIndex)->type() == Layer::CAMERA)
    {
        paintCurrentFrame(painter, blitRect, blockEnd + 1, mObject->getLayerCount() - 1);
    }
}

void CanvasPainter::paintActiveBlock(QPainter& painter, const QRect& blitRect)
{
    // In "current only" mode only the current layer is shown, as before groups existed.
    if (mOptions.eLayerVisibility == LayerVisibility::CURRENTONLY && mObject->getLayer(mCurrentLayerIndex)->type() != Layer::CAMERA)
    {
        paintCurrentFrame(painter, blitRect, mCurrentLayerIndex, mCurrentLayerIndex);
        return;
    }

    int blockStart = 0;
    int blockEnd = 0;
    currentBlockRange(blockStart, blockEnd);
    paintCurrentFrame(painter, blitRect, blockStart, blockEnd);
}

void CanvasPainter::paintGroupBlock(QPainter& painter, const QRect& blitRect, int groupIndex, int endIndex)
{
    if (endIndex <= groupIndex)
    {
        return; // empty group: nothing to composite
    }

    const auto* group = static_cast<const LayerGroup*>(mObject->getLayer(groupIndex));

    // Without opacity, a blend mode or blended children, the group is equivalent to painting
    // its children directly. Then no intermediate buffer is needed.
    if (!needsGroupBuffer(group))
    {
        painter.save();
        paintCurrentFrame(painter, blitRect, groupIndex + 1, endIndex);
        painter.restore();
        return;
    }

    // Otherwise the children are drawn into their own buffer. The group is isolated: its children
    // blend with each other inside the buffer, and the buffer is blended once with the group's
    // opacity and blend mode.
    QImage buffer(mCanvas.size(), QImage::Format_ARGB32_Premultiplied);
    buffer.fill(Qt::transparent);
    {
        QPainter groupPainter;
        initializePainter(groupPainter, buffer, blitRect);
        paintCurrentFrame(groupPainter, blitRect, groupIndex + 1, endIndex);
        groupPainter.end();
    }

    painter.save();
    painter.setOpacity(group->opacity());
    BlendCompositor::composite(painter, buffer, group->blendMode(), blitRect);
    painter.restore();
}

bool CanvasPainter::needsGroupBuffer(const LayerGroup* group) const
{
    if (group->opacity() < 1.0 || group->blendMode() != Layer::BLEND_NORMAL)
    {
        return true;
    }

    // Children with a blend mode must be isolated inside the group.
    const QList<int> ids = LayerHierarchy::subtreeIds(mObject->layerList(), group->id());
    for (int id : ids)
    {
        if (id == group->id()) { continue; }
        const Layer* child = mObject->findLayerById(id);
        if (child != nullptr && child->blendMode() != Layer::BLEND_NORMAL)
        {
            return true;
        }
    }
    return false;
}

int CanvasPainter::subtreeEnd(int index) const
{
    const Layer* root = mObject->getLayer(index);
    if (root->type() != Layer::GROUP)
    {
        return index;
    }

    int end = index;
    for (int j = index + 1; j < mObject->getLayerCount(); ++j)
    {
        if (!isInSubtree(mObject->getLayer(j), root->id()))
        {
            break;
        }
        end = j;
    }
    return end;
}

void CanvasPainter::currentBlockRange(int& start, int& end) const
{
    const int current = mCurrentLayerIndex;
    start = current;

    // Walk up to the outermost ancestor of the current layer.
    int parentId = mObject->getLayer(current)->parentId();
    while (parentId != 0)
    {
        const Layer* parent = mObject->findLayerById(parentId);
        if (parent == nullptr)
        {
            break;
        }
        const int parentIndex = indexOfLayerId(parentId);
        if (parentIndex >= 0 && parentIndex <= start)
        {
            start = parentIndex;
        }
        parentId = parent->parentId();
    }

    end = subtreeEnd(start);
}

bool CanvasPainter::isInSubtree(const Layer* layer, int ancestorId) const
{
    int parentId = layer->parentId();
    while (parentId != 0)
    {
        if (parentId == ancestorId)
        {
            return true;
        }
        const Layer* parent = mObject->findLayerById(parentId);
        if (parent == nullptr)
        {
            return false;
        }
        parentId = parent->parentId();
    }
    return false;
}

int CanvasPainter::indexOfLayerId(int layerId) const
{
    for (int i = 0; i < mObject->getLayerCount(); ++i)
    {
        if (mObject->getLayer(i)->id() == layerId)
        {
            return i;
        }
    }
    return -1;
}

void CanvasPainter::setPaintSettings(const Object* object, int currentLayer, int frame, TiledBuffer* tiledBuffer)
{
    Q_ASSERT(object);
    mObject = object;

    CANVASPAINTER_LOG("Set CurrentLayerIndex = %d", currentLayer);
    mCurrentLayerIndex = currentLayer;
    mFrameNumber = frame;
    mTiledBuffer = tiledBuffer;
}

void CanvasPainter::paint(const QRect& blitRect)
{
    if (usesBlendModes())
    {
        QPainter singlePainter;
        initializePainter(singlePainter, mCanvas, blitRect);
        paintSinglePass(singlePainter, blitRect);
        singlePainter.end();
        return;
    }

    QPainter preLayerPainter;
    QPainter mainPainter;
    QPainter postLayerPainter;

    initializePainter(mainPainter, mCanvas, blitRect);
    paintCanvasBackground(mainPainter);

    initializePainter(preLayerPainter, mPreLayersPixmap, blitRect);
    renderPreLayers(preLayerPainter, blitRect);
    preLayerPainter.end();

    mainPainter.setWorldMatrixEnabled(false);
    mainPainter.drawPixmap(mPointZero, mPreLayersPixmap);
    mainPainter.setWorldMatrixEnabled(true);

    paintActiveBlock(mainPainter, blitRect);

    initializePainter(postLayerPainter, mPostLayersPixmap, blitRect);
    renderPostLayers(postLayerPainter, blitRect);
    postLayerPainter.end();

    mainPainter.setWorldMatrixEnabled(false);
    mainPainter.drawPixmap(mPointZero, mPostLayersPixmap);
    mainPainter.setWorldMatrixEnabled(true);

    mPreLayersPixmapCacheValid = true;
    mPostLayersPixmapCacheValid = true;
}

void CanvasPainter::paintOnionSkinOnLayer(QPainter& painter, const QRect& blitRect, Layer* layer)
{
    mOnionSkinSubPainter.paint(painter, layer, mOnionSkinPainterOptions, mFrameNumber, [&] (OnionSkinPaintState state, int onionFrameNumber) {
        if (state == OnionSkinPaintState::PREV) {
            switch (layer->type())
            {
            case Layer::BITMAP: { paintBitmapOnionSkinFrame(painter, blitRect, layer, onionFrameNumber, true); break; }
            case Layer::VECTOR: { paintVectorOnionSkinFrame(painter, blitRect, layer, onionFrameNumber, true); break; }
            default: break;
            }
        }
        if (state == OnionSkinPaintState::NEXT) {
            switch (layer->type())
            {
            case Layer::BITMAP: { paintBitmapOnionSkinFrame(painter, blitRect, layer, onionFrameNumber, true); break; }
            case Layer::VECTOR: { paintVectorOnionSkinFrame(painter, blitRect, layer, onionFrameNumber, true); break; }
            default: break;
            }
        }
    });
}

void CanvasPainter::paintOnionSkin(QPainter& painter, const QRect& blitRect)
{
    if (!mOptions.bOnionSkinMultiLayer || mOptions.eLayerVisibility == LayerVisibility::CURRENTONLY) {
        Layer* layer = mObject->getLayer(mCurrentLayerIndex);
        paintOnionSkinOnLayer(painter, blitRect, layer);
    } else {
        for (int i = 0; i < mObject->getLayerCount(); i++) {
            Layer* layer = mObject->getLayer(i);
            if (layer == nullptr) { continue; }

            paintOnionSkinOnLayer(painter, blitRect, layer);
        }
    }
}

void CanvasPainter::paintBitmapOnionSkinFrame(QPainter& painter, const QRect& blitRect, Layer* layer, int nFrame, bool colorize)
{
    LayerBitmap* bitmapLayer = static_cast<LayerBitmap*>(layer);

    BitmapImage* bitmapImage = bitmapLayer->getBitmapImageAtFrame(nFrame);

    if (bitmapImage == nullptr) { return; }
    bitmapImage->loadFile(); // Critical! force the BitmapImage to load the image

    QPainter onionSkinPainter;
    initializePainter(onionSkinPainter, mOnionSkinPixmap, blitRect);

    onionSkinPainter.drawImage(bitmapImage->topLeft(), *bitmapImage->image());
    paintOnionSkinFrame(painter, onionSkinPainter, nFrame, colorize, bitmapImage->getOpacity());
}

void CanvasPainter::paintVectorOnionSkinFrame(QPainter& painter, const QRect& blitRect, Layer* layer, int nFrame, bool colorize)
{
    LayerVector* vectorLayer = static_cast<LayerVector*>(layer);

    CANVASPAINTER_LOG("Paint Onion skin vector, Frame = %d", nFrame);
    VectorImage* vectorImage = vectorLayer->getVectorImageAtFrame(nFrame);
    if (vectorImage == nullptr) { return; }

    QPainter onionSkinPainter;
    initializePainter(onionSkinPainter, mOnionSkinPixmap, blitRect);

    vectorImage->paintImage(onionSkinPainter, *mObject, mOptions.bOutlines, mOptions.bThinLines, mOptions.bAntiAlias);
    paintOnionSkinFrame(painter, onionSkinPainter, nFrame, colorize, vectorImage->getOpacity());
}

void CanvasPainter::paintOnionSkinFrame(QPainter& painter, QPainter& onionSkinPainter, int nFrame, bool colorize, qreal frameOpacity)
{
    // Don't transform the image here as we used the viewTransform in the image output
    painter.setWorldMatrixEnabled(false);
    // Remember to adjust overall opacity based on opacity value from image
    onionSkinPainter.setOpacity(frameOpacity - (1.0-painter.opacity()));
    if (colorize)
    {
        QColor colorBrush = Qt::transparent; //no color for the current frame

        // Tint goes from the selected color (100%) to black (0%)
        const qreal tint = qBound(0, mOnionSkinPainterOptions.tint, 100) / 100.0;
        if (nFrame < mFrameNumber)
        {
            const QColor c = mOnionSkinPainterOptions.prevColor;
            colorBrush = QColor::fromRgbF(c.redF() * tint, c.greenF() * tint, c.blueF() * tint);
        }
        else if (nFrame > mFrameNumber)
        {
            const QColor c = mOnionSkinPainterOptions.nextColor;
            colorBrush = QColor::fromRgbF(c.redF() * tint, c.greenF() * tint, c.blueF() * tint);
        }
        onionSkinPainter.setWorldMatrixEnabled(false);

        onionSkinPainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        onionSkinPainter.setBrush(colorBrush);
        onionSkinPainter.drawRect(painter.viewport());
    }
    painter.drawPixmap(mPointZero, mOnionSkinPixmap);
}

void CanvasPainter::paintCurrentBitmapFrame(QPainter& painter, const QRect& blitRect, Layer* layer, bool isCurrentLayer)
{
    LayerBitmap* bitmapLayer = static_cast<LayerBitmap*>(layer);
    BitmapImage* paintedImage = bitmapLayer->getLastBitmapImageAtFrame(mFrameNumber);

    if (paintedImage == nullptr) { return; }
    paintedImage->loadFile(); // Critical! force the BitmapImage to load the image

    const bool isDrawing = mTiledBuffer && !mTiledBuffer->bounds().isEmpty();

    QPainter currentBitmapPainter;
    initializePainter(currentBitmapPainter, mCurrentLayerPixmap, blitRect);

    painter.setWorldMatrixEnabled(false);

    currentBitmapPainter.setOpacity(paintedImage->getOpacity() - (1.0-painter.opacity()));
    currentBitmapPainter.drawImage(paintedImage->topLeft(), *paintedImage->image());

    if (isCurrentLayer && isDrawing)
    {
        currentBitmapPainter.setCompositionMode(mOptions.cmBufferBlendMode);
        const auto tiles = mTiledBuffer->tiles();
        for (const Tile* tile : tiles) {
            currentBitmapPainter.drawPixmap(tile->posF(), tile->pixmap());
        }
    }

    // We do not wish to draw selection transformations on anything but the current layer
    Q_ASSERT(!isDrawing || mSelectionTransform.isIdentity());
    if (isCurrentLayer && mRenderTransform && !isDrawing) {
        paintTransformedSelection(currentBitmapPainter, paintedImage, mSelection);
    }

    BlendCompositor::composite(painter, mCurrentLayerPixmap, layer->blendMode(), blitRect);
}

void CanvasPainter::paintCurrentVectorFrame(QPainter& painter, const QRect& blitRect, Layer* layer, bool isCurrentLayer)
{
    LayerVector* vectorLayer = static_cast<LayerVector*>(layer);
    VectorImage* vectorImage = vectorLayer->getLastVectorImageAtFrame(mFrameNumber);
    if (vectorImage == nullptr)
    {
        return;
    }

    QPainter currentVectorPainter;
    initializePainter(currentVectorPainter, mCurrentLayerPixmap, blitRect);

    const bool isDrawing = mTiledBuffer->isValid();

    if (mRenderTransform) {
        vectorImage->setSelectionTransformation(mSelectionTransform);
    }

    // Paint existing vector image to the painter
    // Remember to adjust opacity based on additional opacity value from the keyframe
    currentVectorPainter.setOpacity(vectorImage->getOpacity() - (1.0-painter.opacity()));
    vectorImage->paintImage(currentVectorPainter, *mObject, mOptions.bOutlines, mOptions.bThinLines, mOptions.bAntiAlias);

    if (isCurrentLayer && isDrawing) {
        currentVectorPainter.setCompositionMode(mOptions.cmBufferBlendMode);

        const auto tiles = mTiledBuffer->tiles();
        for (const Tile* tile : tiles) {
            currentVectorPainter.drawPixmap(tile->posF(), tile->pixmap());
        }
    }

    // Don't transform the image here as we used the viewTransform in the image output
    painter.setWorldMatrixEnabled(false);
    painter.setTransform(QTransform());

    BlendCompositor::composite(painter, mCurrentLayerPixmap, layer->blendMode(), blitRect);
}

void CanvasPainter::paintTransformedSelection(QPainter& painter, BitmapImage* bitmapImage, const QRect& selection) const
{
    // Make sure there is something selected
    if (selection.width() == 0 && selection.height() == 0)
        return;

    QPixmap transformedPixmap = QPixmap(mSelection.size());
    transformedPixmap.fill(Qt::transparent);

    QPainter imagePainter(&transformedPixmap);
    imagePainter.translate(-selection.topLeft());
    imagePainter.drawImage(bitmapImage->topLeft(), *bitmapImage->image());
    imagePainter.end();

    painter.save();

    painter.setTransform(mViewTransform);

    // Clear the painted area to make it look like the content has been erased
    painter.save();
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillRect(selection, QColor(255,255,255,255));
    painter.restore();

    // Multiply the selection and view matrix to get proper rotation and scale values
    // Now the image origin will be topleft
    painter.setTransform(mSelectionTransform*mViewTransform);

    // Draw the selection image separately and on top
    painter.drawPixmap(selection, transformedPixmap);
    painter.restore();
}

/** Paints layers within the specified range for the current frame.
 *
 *  @param painter The painter to paint to
 *  @param startLayer The first layer to paint (inclusive)
 *  @param endLayer The last layer to paint (inclusive)
 */
void CanvasPainter::paintCanvasBackground(QPainter& painter)
{
    if (mObject == nullptr)
    {
        return;
    }

    // Blend modes mix with what is below them, and the export mixes with the canvas color
    // (white by default). The view's background style is only a widget behind the canvas,
    // so when blend modes are in use the same backdrop is painted here to match the export.
    const bool hasCanvasColor = mObject->data()->hasCanvasColor();
    const bool paintBackdrop = hasCanvasColor || usesBlendModes();
    // "Draw over borders" off: the dim is drawn by CameraPainter on top of everything.
    // On: the dim is drawn here, under the layers, so drawings outside the camera stay undimmed.
    const bool dimUnderLayers = mOptions.outsideCameraDrawOver && mOptions.outsideCameraOpacity > 0;
    if (!paintBackdrop && !dimUnderLayers)
    {
        return;
    }
    const QColor backdropColor = hasCanvasColor ? mObject->data()->canvasColor() : QColor(Qt::white);

    const auto cameraLayers = mObject->getLayersByType<LayerCamera>();
    LayerCamera* camera = nullptr;
    for (LayerCamera* cameraLayer : cameraLayers)
    {
        if (cameraLayer->visible())
        {
            camera = cameraLayer;
            break;
        }
    }
    painter.save();
    painter.setOpacity(1.0);
    painter.setPen(Qt::NoPen);

    if (camera == nullptr)
    {
        // No visible camera: fill the whole view so the canvas color stays visible while
        // the camera is hidden. The painter's clip limits this to the area being repainted.
        if (paintBackdrop)
        {
            painter.setBrush(backdropColor);
            painter.setWorldMatrixEnabled(false);
            painter.drawRect(QRect(0, 0, painter.device()->width(), painter.device()->height()));
        }
        painter.restore();
        return;
    }

    const QRect cameraRect = camera->getViewRect();
    const QPolygonF cameraPolygon = camera->getViewAtFrame(mFrameNumber).map(QPolygonF(QRectF(cameraRect)));

    if (paintBackdrop)
    {
        painter.setBrush(backdropColor);
        painter.drawPolygon(cameraPolygon);
    }

    if (dimUnderLayers)
    {
        // Everything in the view outside the camera, in world coordinates.
        const QTransform view = painter.worldTransform();
        const QRectF visibleWorld = view.inverted().mapRect(QRectF(0, 0, painter.device()->width(), painter.device()->height()));
        QPainterPath cameraPath;
        cameraPath.addPolygon(cameraPolygon);
        QPainterPath outsidePath;
        outsidePath.addRect(visibleWorld);
        outsidePath = outsidePath.subtracted(cameraPath);

        const int alpha = qBound(0, mOptions.outsideCameraOpacity, 100) * 255 / 100;
        painter.setBrush(QColor(0, 0, 0, alpha));
        painter.drawPath(outsidePath);
    }
    painter.restore();
}

void CanvasPainter::paintCurrentFrame(QPainter& painter, const QRect& blitRect, int startLayer, int endLayer)
{
    painter.setOpacity(1.0);

    bool isCameraLayer = mObject->getLayer(mCurrentLayerIndex)->type() == Layer::CAMERA;

    for (int i = startLayer; i <= endLayer; ++i)
    {
        Layer* layer = mObject->getLayer(i);

        if (!layer->visible())
        {
            if (layer->type() == Layer::GROUP)
            {
                i = subtreeEnd(i); // hidden group hides its whole subtree
            }
            continue;
        }

        if (layer->type() == Layer::GROUP)
        {
            // Groups are never skipped by Isolate: their children are filtered when painted inside.
            const int groupEnd = subtreeEnd(i);
            paintGroupBlock(painter, blitRect, i, groupEnd);
            i = groupEnd;
            continue;
        }

        if (mOptions.bIsolate && !LayerHierarchy::passesFilter(mObject->layerList(), layer, mOptions.nIsolateMode, mObject->getLayer(mCurrentLayerIndex)))
        {
            continue;
        }

        if (mOptions.eLayerVisibility == LayerVisibility::RELATED && !isCameraLayer)
        {
            painter.setOpacity(calculateRelativeOpacityForLayer(mCurrentLayerIndex, i, mOptions.fLayerVisibilityThreshold));
        }
        bool isCurrentLayer = mCurrentLayerIndex == i;

        CANVASPAINTER_LOG("  Render Layer[%d] %s", i, layer->name());
        switch (layer->type())
        {
        case Layer::BITMAP: { paintCurrentBitmapFrame(painter, blitRect, layer, isCurrentLayer); break; }
        case Layer::VECTOR: { paintCurrentVectorFrame(painter, blitRect, layer, isCurrentLayer); break; }
        default: break;
        }
    }
}
