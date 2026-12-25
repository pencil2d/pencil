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
#include "onionskinsubpainter.h"

#include <QPainter>

#include "keyframe.h"
#include "layer.h"
#include "onionskinpainteroptions.h"

OnionSkinSubPainter::OnionSkinSubPainter()
{
}

void OnionSkinSubPainter::paint(QPainter& painter, const Layer* layer, const OnionSkinPainterOptions& options, int frameIndex, const std::function<void(OnionSkinPaintState, int)>& state) const
{
    if (!options.enabledWhilePlaying && options.isPlaying) { return; }

    if (layer->visible() == false)
        return;

    if (layer->keyFrameCount() == 0)
        return;

    if (options.skinPrevFrames && frameIndex >= 1)
    {
        // Paint onion skin before current frame, each frame with its own opacity.
        int onionFrameNumber = layer->getPreviousFrameNumber(frameIndex, options.isAbsolute);
        KeyFrame* currentAbsoluteFrame = layer->getLastKeyFrameAtPosition(frameIndex);
        int currentAbsoluteFrameNumber = currentAbsoluteFrame ? currentAbsoluteFrame->pos() : -1;

        int onionPosition = 0;
        while (onionPosition < options.framesToSkinPrev)
        {
            // We've gone below the first frame, stop iterating
            if (onionFrameNumber < 1) {
                break;
            }

            // When in absolute mode, we don't skin the current absolute frame
            // otherwise, if absolute is off and the current frame is in range, will be painted
            if (!options.isAbsolute || onionFrameNumber != currentAbsoluteFrameNumber) {
                const int opacity = options.prevOpacity[qMin(onionPosition, 9)];
                if (opacity > 0 && options.prevEnabled[qMin(onionPosition, 9)]) {
                    painter.setOpacity(opacity / 100.0);
                    state(OnionSkinPaintState::PREV, onionFrameNumber);
                }
                onionPosition++;
            }

            onionFrameNumber = layer->getPreviousFrameNumber(onionFrameNumber, options.isAbsolute);
        }
    }

    state(OnionSkinPaintState::CURRENT, frameIndex);

    if (options.skinNextFrames)
    {
        // Paint onion skin after current frame, each frame with its own opacity.
        int onionFrameNumber = layer->getNextFrameNumber(frameIndex, options.isAbsolute);
        int onionPosition = 0;

        while (onionPosition < options.framesToSkinNext && onionFrameNumber > 0)
        {
            const int opacity = options.nextOpacity[qMin(onionPosition, 9)];
            if (opacity > 0 && options.nextEnabled[qMin(onionPosition, 9)]) {
                painter.setOpacity(opacity / 100.0);
                state(OnionSkinPaintState::NEXT, onionFrameNumber);
            }

            onionFrameNumber = layer->getNextFrameNumber(onionFrameNumber, options.isAbsolute);
            onionPosition++;
        }
    }
}
