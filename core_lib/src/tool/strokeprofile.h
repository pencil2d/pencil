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

#ifndef STROKEPROFILE_H
#define STROKEPROFILE_H

#include <QColor>
#include <QHash>
#include <QSet>

#include "layer.h"
#include "pencildef.h"
#include "strokeengine.h"
#include "toolproperties.h"

/// Identifies one of the built-in bitmap stroke tools.
enum class StrokeProfileId
{
    Pencil,
    Pen,
    Brush,
    Eraser,
    Smudge
};

/// How a stroke profile turns its sampled points into paint.
enum class StrokeEffect
{
    Paint,       ///< Every dab is drawn on the bitmap with ScribbleArea::drawDab.
    BufferEffect ///< The stroke samples and modifies the bitmap buffer (Smudge).
};

/// Describes a stroke tool as data: where its settings live, which properties it
/// exposes and how those properties resolve to a StrokeStyle.
///
/// The profile carries the same defaults and per-layer property visibility that
/// each legacy tool class declared in its loadSettings().
struct StrokeProfile
{
    StrokeProfileId id = StrokeProfileId::Pen;
    ToolType toolType = PEN;
    const char* name = ""; ///< ToolProperties group and legacy settings prefix (typeName()).
    StrokeEffect effect = StrokeEffect::Paint;

    /// Fixed style values used when the matching "*FromSettings" flag is false.
    StrokeStyle style;

    /// Properties that drive the style (true = read from StrokeToolProperties).
    bool tipFromSettings = false;
    bool antialiasingFromSettings = false;
    bool pressureSizeFromSettings = false;
    bool pressureOpacityFromSettings = false;
    bool spacingPressureFromSettings = false;
    bool alwaysFeatherFromSettings = false;
    bool compositionFromSettings = false;
    bool textureFromSettings = false;

    /// Paint color forced by the profile (invalid = use the editor front color).
    QColor forcedColor;

    QHash<int, PropertyInfo> propertyInfo;
    QHash<int, QSet<Layer::LAYER_TYPE>> propertyUsed;
};

namespace StrokeProfiles
{
const StrokeProfile& pencil();
const StrokeProfile& pen();
const StrokeProfile& brush();
const StrokeProfile& eraser();
const StrokeProfile& smudge();

/// Returns the profile for a ToolType. Falls back to the Pen profile.
const StrokeProfile& forToolType(ToolType type);
}

#endif // STROKEPROFILE_H
