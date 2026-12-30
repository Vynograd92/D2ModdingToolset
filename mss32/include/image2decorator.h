/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/bartonsun/D2ModdingToolset)
 * Copyright (C) 2026 Max Vynogradov.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef IMAGE2DECORATOR_H
#define IMAGE2DECORATOR_H

#include "mqimage2.h"
#include "mqpoint.h"
#include "mqrect.h"
#include <functional>
#include <memory>

namespace hooks {

struct ImageDeleter
{
    void operator()(game::IMqImage2* image) const
    {
        image->vftable->destructor(image, 1);
    }
};

using ImagePtr = std::unique_ptr<game::IMqImage2, ImageDeleter>;

/** Arguments of game::IMqImage2Vftable::Render, all pointers except renderer can be null. */
struct ImageRenderParams
{
    game::IMqRenderer2* renderer;
    const game::CMqPoint* start;
    const game::CMqPoint* offset;
    const game::CMqPoint* size;
    const game::CMqRect* area;
};

/** Draws source image as is. Does nothing if the image is null. */
void renderImage(const game::IMqImage2* image, const ImageRenderParams& params);

/** Draws image of its own size at the position. */
void renderImage(const game::IMqImage2* image,
                 game::IMqRenderer2* renderer,
                 const game::CMqPoint& position,
                 const game::CMqRect* area);

/**
 * Called instead of drawing the source image.
 * Images must not be created here: the renderer does not register new textures
 * while it draws a frame.
 */
using ImageRenderCallback = std::function<void(const game::IMqImage2* source,
                                               const ImageRenderParams& params)>;

/**
 * Creates image that forwards everything to the source one except drawing.
 * Takes ownership of the source. Returned image is owned by the caller
 * and can be passed to the game.
 */
game::IMqImage2* createImageDecorator(game::IMqImage2* source, ImageRenderCallback render);

/** Creates image of the specified size that is drawn only by the callback. */
game::IMqImage2* createCallbackImage(const game::CMqPoint& size, ImageRenderCallback render);

} // namespace hooks

#endif // IMAGE2DECORATOR_H
