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

#ifndef BLENDCOMPOSITOR_H
#define BLENDCOMPOSITOR_H

#include <QPainter>
#include <QRect>

#include "layer.h"

class QImage;
class QPixmap;

/**
 * Composites a layer's rendered content onto the device of a painter using the layer's blend mode.
 *
 * Most modes map directly to QPainter::CompositionMode. Color and Luminosity are non-separable
 * (they mix the R, G and B channels together), so Qt cannot express them. Those are computed per
 * pixel with the W3C compositing formulas, restricted to the requested rectangle.
 *
 * All rectangles and positions are in device coordinates. The painter's world transform is
 * ignored and restored, and its opacity multiplies the layer alpha as with drawPixmap.
 */
namespace BlendCompositor
{
    /** Returns true for modes that Qt cannot express and need the per-pixel path. */
    bool isNonSeparable(Layer::BlendMode mode);

    /** Maps a separable mode to its Qt equivalent. Returns false for non-separable modes. */
    bool qtCompositionMode(Layer::BlendMode mode, QPainter::CompositionMode& outMode);

    /** Composites a full layer pixmap. The pixmap origin is the device origin. */
    void composite(QPainter& painter, const QPixmap& layer, Layer::BlendMode mode, const QRect& rect);

    /** Composites a full layer image. The image origin is the device origin. */
    void composite(QPainter& painter, const QImage& layer, Layer::BlendMode mode, const QRect& rect);
}

#endif
