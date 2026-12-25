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

#include "blendcompositor.h"

#include <algorithm>
#include <QImage>
#include <QPaintDevice>
#include <QPixmap>

namespace
{
// ---- Non-separable helpers (W3C Compositing and Blending, section 11) ----
// Colors are float RGB in [0, 1].

struct Rgb
{
    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
};

float lum(const Rgb& c)
{
    return 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
}

// Pulls an out-of-gamut color back into [0, 1] while keeping its luminosity.
Rgb clipColor(Rgb c)
{
    const float l = lum(c);
    const float n = std::min({c.r, c.g, c.b});
    const float x = std::max({c.r, c.g, c.b});
    if (n < 0.f && l - n > 1e-6f)
    {
        c.r = l + (c.r - l) * l / (l - n);
        c.g = l + (c.g - l) * l / (l - n);
        c.b = l + (c.b - l) * l / (l - n);
    }
    if (x > 1.f && x - l > 1e-6f)
    {
        c.r = l + (c.r - l) * (1.f - l) / (x - l);
        c.g = l + (c.g - l) * (1.f - l) / (x - l);
        c.b = l + (c.b - l) * (1.f - l) / (x - l);
    }
    return c;
}

// Moves a color to the given luminosity, keeping its hue.
Rgb setLum(Rgb c, float l)
{
    const float d = l - lum(c);
    c.r += d;
    c.g += d;
    c.b += d;
    return clipColor(c);
}

// B(cb, cs) for the two non-separable modes. cb is the backdrop, cs the source.
Rgb blendNonSeparable(Layer::BlendMode mode, const Rgb& cb, const Rgb& cs)
{
    if (mode == Layer::BLEND_COLOR)
    {
        return setLum(cs, lum(cb));
    }
    // Luminosity
    return setLum(cb, lum(cs));
}

// Blends a region of the backdrop with a layer image, both premultiplied ARGB32 and the same size.
// The result overwrites the backdrop. The layer's alpha is multiplied by opacity first.
void blendRegion(QImage& backdrop, const QImage& layer, Layer::BlendMode mode, qreal opacity)
{
    const int width = backdrop.width();
    const int height = backdrop.height();
    const float op = static_cast<float>(qBound(0.0, opacity, 1.0));

    for (int y = 0; y < height; ++y)
    {
        const QRgb* src = reinterpret_cast<const QRgb*>(layer.constScanLine(y));
        QRgb* dst = reinterpret_cast<QRgb*>(backdrop.scanLine(y));

        for (int x = 0; x < width; ++x)
        {
            const int srcA0 = qAlpha(src[x]);
            if (srcA0 == 0 || op <= 0.f)
            {
                continue; // nothing to add, backdrop stays as it is
            }

            // Un-premultiply the source and the backdrop.
            const float as0 = srcA0 / 255.f;
            const Rgb cs{qRed(src[x]) / 255.f / as0, qGreen(src[x]) / 255.f / as0, qBlue(src[x]) / 255.f / as0};

            const float as = as0 * op;
            const int dstA = qAlpha(dst[x]);
            const float ab = dstA / 255.f;

            Rgb cb;
            if (dstA > 0)
            {
                cb = {qRed(dst[x]) / 255.f / ab, qGreen(dst[x]) / 255.f / ab, qBlue(dst[x]) / 255.f / ab};
            }

            const Rgb b = blendNonSeparable(mode, cb, cs);

            // W3C: co = cs*as*(1-ab) + cb*ab*(1-as) + as*ab*B(cb, cs), then premultiplied.
            // Here cs is the source color, so the source term uses the premultiplied source with opacity.
            const float ao = as + ab - as * ab;
            auto channel = [&](float csC, float cbC, float bC) {
                const float co = csC * as * (1.f - ab) + cbC * ab * (1.f - as) + as * ab * bC;
                return std::clamp(co, 0.f, ao);
            };

            const float r = channel(cs.r, cb.r, b.r);
            const float g = channel(cs.g, cb.g, b.g);
            const float bl = channel(cs.b, cb.b, b.b);

            dst[x] = qRgba(static_cast<int>(r * 255.f + 0.5f),
                           static_cast<int>(g * 255.f + 0.5f),
                           static_cast<int>(bl * 255.f + 0.5f),
                           static_cast<int>(ao * 255.f + 0.5f));
        }
    }
}

// Reads the device pixels inside rect as a premultiplied image.
QImage readDevice(QPaintDevice* device, const QRect& rect)
{
    if (device->devType() == QInternal::Image)
    {
        return static_cast<QImage*>(device)->copy(rect).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    return static_cast<QPixmap*>(device)->copy(rect).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// Non-separable path: blends the layer over the device, only inside area.
// source must already be cropped to area, so both images share the same origin.
void compositeNonSeparable(QPainter& painter, const QImage& source, Layer::BlendMode mode, const QRect& area)
{
    QPaintDevice* device = painter.device();
    if (device == nullptr || area.isEmpty())
    {
        return;
    }

    QImage backdrop = readDevice(device, area);
    blendRegion(backdrop, source, mode, painter.opacity());

    painter.save();
    painter.setWorldMatrixEnabled(false);
    painter.setOpacity(1.0);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(area.topLeft(), backdrop);
    painter.restore();
}
} // namespace

bool BlendCompositor::isNonSeparable(Layer::BlendMode mode)
{
    return mode == Layer::BLEND_COLOR || mode == Layer::BLEND_LUMINOSITY;
}

bool BlendCompositor::qtCompositionMode(Layer::BlendMode mode, QPainter::CompositionMode& outMode)
{
    switch (mode)
    {
    case Layer::BLEND_NORMAL:      outMode = QPainter::CompositionMode_SourceOver; return true;
    case Layer::BLEND_MULTIPLY:    outMode = QPainter::CompositionMode_Multiply; return true;
    case Layer::BLEND_SCREEN:      outMode = QPainter::CompositionMode_Screen; return true;
    case Layer::BLEND_OVERLAY:     outMode = QPainter::CompositionMode_Overlay; return true;
    case Layer::BLEND_SOFT_LIGHT:  outMode = QPainter::CompositionMode_SoftLight; return true;
    case Layer::BLEND_ADD:         outMode = QPainter::CompositionMode_Plus; return true;
    case Layer::BLEND_COLOR_DODGE: outMode = QPainter::CompositionMode_ColorDodge; return true;
    default:                       return false;
    }
}

void BlendCompositor::composite(QPainter& painter, const QPixmap& layer, Layer::BlendMode mode, const QRect& rect)
{
    if (isNonSeparable(mode))
    {
        const QRect area = rect.intersected(QRect(0, 0, layer.width(), layer.height()));
        if (!area.isEmpty())
        {
            const QImage source = layer.copy(area).toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
            compositeNonSeparable(painter, source, mode, area);
        }
        return;
    }

    QPainter::CompositionMode cm = QPainter::CompositionMode_SourceOver;
    qtCompositionMode(mode, cm);

    painter.save();
    painter.setWorldMatrixEnabled(false);
    painter.setCompositionMode(cm);
    painter.drawPixmap(QPoint(0, 0), layer);
    painter.restore();
}

void BlendCompositor::composite(QPainter& painter, const QImage& layer, Layer::BlendMode mode, const QRect& rect)
{
    if (isNonSeparable(mode))
    {
        const QRect area = rect.intersected(QRect(0, 0, layer.width(), layer.height()));
        if (!area.isEmpty())
        {
            const QImage source = layer.copy(area).convertToFormat(QImage::Format_ARGB32_Premultiplied);
            compositeNonSeparable(painter, source, mode, area);
        }
        return;
    }

    QPainter::CompositionMode cm = QPainter::CompositionMode_SourceOver;
    qtCompositionMode(mode, cm);

    painter.save();
    painter.setWorldMatrixEnabled(false);
    painter.setCompositionMode(cm);
    painter.drawImage(QPoint(0, 0), layer);
    painter.restore();
}
