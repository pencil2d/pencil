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

#ifndef BRUSHTEXTURE_H
#define BRUSHTEXTURE_H

#include <QColor>
#include <QHash>
#include <QImage>
#include <QPoint>
#include <QString>

#include "strokeengine.h"

/// An image used by the brush as a stamp tip or as a paper-grain pattern.
///
/// The image is converted into a coverage mask: its alpha channel when it has
/// transparent pixels, otherwise the inverse of its luminance (dark = more paint).
/// Scaled and tinted variants are cached, so repeated dabs of the same size
/// do not rescale the source image.
class BrushTexture
{
public:
    /// Converts an image into a coverage mask (ARGB32, white RGB, alpha = coverage).
    static QImage maskFromImage(const QImage& source);

    /// Loads the texture from disk. On failure the texture is cleared and false is returned.
    bool load(const QString& path);
    void clear();

    bool isValid() const { return !mMask.isNull(); }
    const QString& path() const { return mPath; }

    /// Square tip of the given size, tinted with color (ARGB32, not premultiplied).
    QImage tip(int size, const QColor& color) const;

    /// Pattern tile sized by scalePercent of the native image size. Alpha is the
    /// coverage blended with full transparency according to strengthPercent.
    QImage patternTile(qreal scalePercent, qreal strengthPercent) const;

    /// Renders one textured dab. Returns the image to composite and sets origin
    /// to its top-left corner in canvas coordinates. Returns a null image when
    /// the texture is invalid or the dab mode is not a texture mode.
    QImage renderDab(const StrokeDab& dab, const QColor& color, QPoint& origin) const;

private:
    QImage mMask;
    QString mPath;

    mutable QHash<quint64, QImage> mTipCache;
    mutable QHash<quint64, QImage> mPatternCache;
};

#endif // BRUSHTEXTURE_H
