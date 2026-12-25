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

#ifndef ONIONSKINPAINTEROPTIONS_H
#define ONIONSKINPAINTEROPTIONS_H

#include <array>

#include <QColor>

struct OnionSkinPainterOptions {
    bool enabledWhilePlaying = false;
    bool isPlaying = false;
    bool skinPrevFrames = false;
    bool skinNextFrames = false;
    bool colorizePrevFrames = false;
    bool colorizeNextFrames = false;
    int framesToSkinPrev = 0;
    int framesToSkinNext = 0;
    bool isAbsolute = false;

    // Opacity in percent of each onion skin frame, nearest frame first
    std::array<int, 10> prevOpacity{{50, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
    std::array<int, 10> nextOpacity{{50, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
    // Switch of each onion frame, independent of its opacity
    std::array<bool, 10> prevEnabled{{true, true, true, true, true, true, true, true, true, true}};
    std::array<bool, 10> nextEnabled{{true, true, true, true, true, true, true, true, true, true}};
    // Tint: 100 keeps the color, 0 turns the onion skin black
    int tint = 100;
    QColor prevColor = Qt::red;
    QColor nextColor = Qt::blue;
};
#endif // ONIONSKINPAINTEROPTIONS_H
