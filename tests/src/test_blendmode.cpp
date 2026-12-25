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
#include "catch.hpp"

#include <cstdlib>
#include <QDomDocument>
#include <QImage>
#include <QPainter>

#include "blendcompositor.h"
#include "layer.h"
#include "layerbitmap.h"

namespace
{
// Compares a channel with a tolerance, since the blend math works in floats.
bool near(int actual, int expected, int tolerance = 3)
{
    return std::abs(actual - expected) <= tolerance;
}

// Blends a 1x1 layer pixel over a 1x1 backdrop pixel and returns the result.
QRgb blendPixel(QRgb backdropColor, QRgb layerColor, Layer::BlendMode mode)
{
    QImage backdrop(1, 1, QImage::Format_ARGB32_Premultiplied);
    backdrop.fill(backdropColor);
    QImage layer(1, 1, QImage::Format_ARGB32_Premultiplied);
    layer.fill(layerColor);

    QPainter painter(&backdrop);
    BlendCompositor::composite(painter, layer, mode, QRect(0, 0, 1, 1));
    painter.end();
    return backdrop.pixel(0, 0);
}
}

TEST_CASE("Blend mode defaults to Normal and is stored per layer", "[BlendMode]")
{
    LayerBitmap layer(1);
    CHECK(layer.blendMode() == Layer::BLEND_NORMAL);

    layer.setBlendMode(Layer::BLEND_MULTIPLY);
    CHECK(layer.blendMode() == Layer::BLEND_MULTIPLY);
}

TEST_CASE("Blend mode survives a save and load round trip", "[BlendMode]")
{
    LayerBitmap original(3);
    original.setBlendMode(Layer::BLEND_LUMINOSITY);

    QDomDocument doc;
    QDomElement element = original.createBaseDomElement(doc);
    CHECK(element.attribute("blendMode").toInt() == static_cast<int>(Layer::BLEND_LUMINOSITY));

    LayerBitmap loaded(0);
    loaded.loadBaseDomElement(element);
    CHECK(loaded.blendMode() == Layer::BLEND_LUMINOSITY);
}

TEST_CASE("Files without a blend mode attribute load as Normal", "[BlendMode]")
{
    QDomDocument doc;
    QDomElement element = doc.createElement("layer");
    element.setAttribute("id", 4);
    element.setAttribute("name", "old layer");

    LayerBitmap loaded(0);
    loaded.loadBaseDomElement(element);
    CHECK(loaded.blendMode() == Layer::BLEND_NORMAL);
}

TEST_CASE("Separable modes map to Qt composition modes", "[BlendMode]")
{
    QPainter::CompositionMode mode = QPainter::CompositionMode_SourceOver;
    CHECK(BlendCompositor::qtCompositionMode(Layer::BLEND_MULTIPLY, mode));
    CHECK(mode == QPainter::CompositionMode_Multiply);
    CHECK(BlendCompositor::qtCompositionMode(Layer::BLEND_ADD, mode));
    CHECK(mode == QPainter::CompositionMode_Plus);
    CHECK_FALSE(BlendCompositor::qtCompositionMode(Layer::BLEND_COLOR, mode));
    CHECK_FALSE(BlendCompositor::qtCompositionMode(Layer::BLEND_LUMINOSITY, mode));
}

TEST_CASE("Multiply darkens the backdrop by the layer color", "[BlendMode]")
{
    // 128 * 255 / 255 = 128 in red, and 0 in green and blue.
    const QRgb result = blendPixel(qRgb(128, 128, 128), qRgb(255, 0, 0), Layer::BLEND_MULTIPLY);
    CHECK(near(qRed(result), 128));
    CHECK(near(qGreen(result), 0));
    CHECK(near(qBlue(result), 0));
}

TEST_CASE("Color mode keeps the backdrop luminosity and takes the layer hue", "[BlendMode]")
{
    // Backdrop gray 0.5 has luminosity 0.5. Pure red set to 0.5 luminosity is (1, 0.286, 0.286).
    const QRgb result = blendPixel(qRgb(128, 128, 128), qRgb(255, 0, 0), Layer::BLEND_COLOR);
    CHECK(near(qRed(result), 255));
    CHECK(near(qGreen(result), 73));
    CHECK(near(qBlue(result), 73));
}

TEST_CASE("Luminosity mode keeps the layer luminosity and takes the backdrop hue", "[BlendMode]")
{
    // Layer gray 128 has luminosity 0.5. Backdrop gray is also neutral, so the result is gray at 0.5.
    // Using a red backdrop instead, the hue and saturation of red are kept at luminosity 0.5.
    const QRgb gray = blendPixel(qRgb(255, 0, 0), qRgb(128, 128, 128), Layer::BLEND_LUMINOSITY);
    CHECK(near(qRed(gray), 255));
    CHECK(near(qGreen(gray), 73));
    CHECK(near(qBlue(gray), 73));

    // Backdrop gray 128 with a red layer: luminosity of red is 0.3, so the result is gray 0.3 (about 77).
    const QRgb dark = blendPixel(qRgb(128, 128, 128), qRgb(255, 0, 0), Layer::BLEND_LUMINOSITY);
    CHECK(near(qRed(dark), 77));
    CHECK(near(qGreen(dark), 77));
    CHECK(near(qBlue(dark), 77));
}
