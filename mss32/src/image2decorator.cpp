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

#include "image2decorator.h"
#include "dynamiccast.h"

namespace hooks {

namespace {

struct ImageDecorator : game::IMqImage2
{
    ImagePtr source;
    game::CMqPoint size{};
    ImageRenderCallback render;
};

void __fastcall decoratorDtor(ImageDecorator* thisptr, int /*%edx*/, char flags)
{
    if (flags & 1) {
        delete thisptr;
        return;
    }

    thisptr->~ImageDecorator();
}

game::CMqPoint* __fastcall decoratorGetSize(const ImageDecorator* thisptr,
                                            int /*%edx*/,
                                            game::CMqPoint* size)
{
    const auto source = thisptr->source.get();
    if (source) {
        return source->vftable->getSize(source, size);
    }

    *size = thisptr->size;
    return size;
}

std::uint32_t __fastcall decoratorSetImageIndex(ImageDecorator* thisptr,
                                                int /*%edx*/,
                                                std::uint32_t index)
{
    const auto source = thisptr->source.get();
    return source ? source->vftable->setImageIndex(source, index) : 0;
}

std::uint32_t __fastcall decoratorGetImageIndex(const ImageDecorator* thisptr, int /*%edx*/)
{
    const auto source = thisptr->source.get();
    return source ? source->vftable->getImageIndex(source) : 0;
}

std::uint32_t __fastcall decoratorGetImagesCount(const ImageDecorator* thisptr, int /*%edx*/)
{
    const auto source = thisptr->source.get();
    return source ? source->vftable->getImagesCount(source) : 1;
}

void __fastcall decoratorRender(const ImageDecorator* thisptr,
                                int /*%edx*/,
                                game::IMqRenderer2* renderer,
                                const game::CMqPoint* start,
                                const game::CMqPoint* offset,
                                const game::CMqPoint* size,
                                const game::CMqRect* area)
{
    thisptr->render(thisptr->source.get(), {renderer, start, offset, size, area});
}

void __fastcall decoratorSetUnknown(ImageDecorator* thisptr, int /*%edx*/)
{
    const auto source = thisptr->source.get();
    if (source) {
        source->vftable->setUnknown(source);
    }
}

void __fastcall decoratorResetUnknown(ImageDecorator* thisptr, int /*%edx*/)
{
    const auto source = thisptr->source.get();
    if (source) {
        source->vftable->resetUnknown(source);
    }
}

int __fastcall decoratorMethod8(ImageDecorator* thisptr, int /*%edx*/)
{
    const auto source = thisptr->source.get();
    return source ? source->vftable->method8(source) : 0;
}

/** Name does not match any class of the game, so dynamic casts to them return nullptr. */
struct DecoratorTypeDescriptor
{
    const void* vftable;
    void* spare;
    char name[32];
};

/** The game uses dynamic_cast on some images, it needs a valid description of the class. */
const game::CompleteObjectLocator* getDecoratorLocator()
{
    using namespace game;

    // clang-format off
    alignas(8) static DecoratorTypeDescriptor descriptor{
        RttiApi::typeInfoVftable(),
        nullptr,
        ".?AUImageDecorator@hooks@@",
    };

    static BaseClassDescriptor baseClassDescriptor{
        reinterpret_cast<TypeDescriptor*>(&descriptor),
        0u,
        PMD{0, -1, 0},
        0u,
    };

    static BaseClassArray baseClassArray{
        &baseClassDescriptor,
    };

    static ClassHierarchyDescriptor hierarchyDescriptor{
        0,
        0,
        1u,
        &baseClassArray,
    };

    static CompleteObjectLocator locator{
        0u,
        0u,
        0u,
        reinterpret_cast<TypeDescriptor*>(&descriptor),
        &hierarchyDescriptor,
    };
    // clang-format on

    return &locator;
}

const game::IMqImage2Vftable* getDecoratorVftable()
{
    using Vftable = game::IMqImage2Vftable;

    static const game::RttiInfo<Vftable> rttiInfo{
        getDecoratorLocator(),
        {
            (Vftable::Destructor)decoratorDtor,
            (Vftable::GetSize)decoratorGetSize,
            (Vftable::SetImageIndex)decoratorSetImageIndex,
            (Vftable::GetImageIndex)decoratorGetImageIndex,
            (Vftable::GetImagesCount)decoratorGetImagesCount,
            (Vftable::Render)decoratorRender,
            (Vftable::SetUnknown)decoratorSetUnknown,
            (Vftable::ResetUnknown)decoratorResetUnknown,
            (Vftable::Method8)decoratorMethod8,
        },
    };

    return &rttiInfo.vftable;
}

ImageDecorator* createDecorator(ImageRenderCallback render)
{
    auto decorator = new ImageDecorator();
    decorator->vftable = const_cast<game::IMqImage2Vftable*>(getDecoratorVftable());
    decorator->render = std::move(render);
    return decorator;
}

} // namespace

void renderImage(const game::IMqImage2* image, const ImageRenderParams& params)
{
    if (image) {
        image->vftable->render(image, params.renderer, params.start, params.offset, params.size,
                               params.area);
    }
}

void renderImage(const game::IMqImage2* image,
                 game::IMqRenderer2* renderer,
                 const game::CMqPoint& position,
                 const game::CMqRect* area)
{
    if (!image) {
        return;
    }

    game::CMqPoint size{};
    image->vftable->getSize(image, &size);

    const game::CMqPoint offset{};
    image->vftable->render(image, renderer, &position, &offset, &size, area);
}

game::IMqImage2* createImageDecorator(game::IMqImage2* source, ImageRenderCallback render)
{
    auto decorator = createDecorator(std::move(render));
    decorator->source.reset(source);
    return decorator;
}

game::IMqImage2* createCallbackImage(const game::CMqPoint& size, ImageRenderCallback render)
{
    auto decorator = createDecorator(std::move(render));
    decorator->size = size;
    return decorator;
}

} // namespace hooks
