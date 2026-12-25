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

#include "tile.h"

#include <QPainter>

Tile::Tile(const QPoint& pos, QSize size):
    mTilePixmap(size),
    mHighPrecision(size, QImage::Format_RGBA64_Premultiplied),
    mPosF(pos),
    mPos(pos),
    mBounds(pos, size),
    mSize(size)
{
    clear(); //Default tiles are transparent
}

Tile::~Tile()
{
}

void Tile::load(const QImage& image, const QPoint& topLeft)
{
    QPainter painter(&mTilePixmap);

    painter.translate(-mPos);
    painter.drawImage(topLeft, image);
    painter.end();
}

void Tile::clear()
{
    mHighPrecision.fill(Qt::transparent);
    mTilePixmap.fill(Qt::transparent);
}

void Tile::syncPixmap()
{
    // One rounding step to 8 bits per refresh; the accumulator keeps full 16-bit precision.
    const QImage converted = mHighPrecision.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    mTilePixmap = QPixmap::fromImage(converted);
}
