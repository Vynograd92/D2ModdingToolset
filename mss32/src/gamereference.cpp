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

#include "gamereference.h"
#include "battleoptions.h"
#include "autodialog.h"
#include "cursorimpl.h"
#include "formattedtext.h"
#include "gamereferencedata.h"
#include "image2decorator.h"
#include "image2fill.h"
#include "image2scaled.h"
#include "image2text.h"
#include "interfaceutils.h"
#include "inventoryview.h"
#include "itempopuphooks.h"
#include "mempool.h"
#include "mqimage2.h"
#include "originalfunctions.h"
#include "quicksavehook.h"
#include "tileinfo.h"
#include "turnreplay.h"
#include "usersettings.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <spdlog/spdlog.h>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace hooks {

using game::CMqPoint;
using game::CMqRect;
using Section = ReferenceSection;
using Text = ReferenceText;

/** Size of the background image, an open book. */
static constexpr CMqPoint bookSize{800, 600};
/** Position of the 800x600 hole inside of the border image. */
static constexpr CMqPoint framePosition{112, 84};
/** Visible part of the border. */
static constexpr int frameWidth{16};
/** Position of the second column of the card, not scaled. */
static constexpr int defaultValueColumn{112};
static constexpr int scrollBarWidth{6};
static constexpr int linkUnderlineWidth{120};
/** Wider than the list, long names are clipped instead of being wrapped. */
static constexpr int rowTextWidth{800};

/** Number of lord categories. */
static constexpr int lordsCount{3};

enum class Label : int
{
    Section,
    Search = Section + static_cast<int>(ReferenceSection::Count),
    Group,
    Level,
    Order,
    Nothing,
    Shown,
    Hint,
    /** Hint shown along with the back button. */
    ShortHint,
    Back,
    UnitLevel,
    UnitLevelMinus5,
    UnitLevelMinus1,
    UnitLevelValue,
    UnitLevelPlus1,
    UnitLevelPlus5,
    UnitLevelBase,
    Lord,
    Count = Lord + lordsCount,
};

/**
 * Positions of the window parts relative to the window.
 * The window is enlarged when the screen has a free space, for example on the strategic map.
 */
struct Layout
{
    using LabelAreas = std::array<CMqRect, static_cast<std::size_t>(Label::Count)>;

    void update(const CMqPoint& newScreenSize)
    {
        // The renderer does not create textures larger than 1152 pixels
        static constexpr double maxScale{1.4};
        static constexpr double largeFontScale{1.25};

        screenSize = newScreenSize;
        scale = (std::min)(static_cast<double>(screenSize.x - 2 * frameWidth) / bookSize.x,
                           static_cast<double>(screenSize.y - 2 * frameWidth) / bookSize.y);
        scale = std::clamp(scale, 1.0, maxScale);

        const bool largeFont = scale >= largeFontScale;
        font = largeFont ? "\\fNormal;" : "\\fSmall;";
        rowHeight = largeFont ? 22 : 18;

        windowSize = {scaled(bookSize.x), scaled(bookSize.y)};
        leftPageX = scaled(72);
        leftPageRight = scaled(372);
        rightPageX = scaled(450);
        rightPageRight = scaled(742);
        resourceIconSize = {rowHeight * 7 / 6, rowHeight};

        const int top = scaled(42);
        const int bottom = scaled(476);
        listArea = {leftPageX, top + 4 * rowHeight + 10, leftPageRight - 10, bottom};
        cardArea = {rightPageX, top + 2, rightPageRight - 10, bottom - 2};
        levelArea = {rightPageX, top, rightPageRight, top + rowHeight};

        const auto row = [this](int left, int rowTop, int right) {
            return CMqRect{left, rowTop, right, rowTop + rowHeight};
        };
        const auto left = [this](int offset) {
            return leftPageX + scaled(offset);
        };
        const auto right = [this](int offset) {
            return rightPageX + scaled(offset);
        };

        const int search = top + 2 * rowHeight + 4;
        const int filters = search + rowHeight + 2;
        const int footer = bottom + 1;
        labelAreas = {{
            // Sections, columns of both rows are the same
            row(left(-2), top, left(46)),
            row(left(52), top, left(120)),
            row(left(126), top, left(178)),
            row(left(184), top, leftPageRight),
            row(left(-2), top + rowHeight, left(46)),
            row(left(52), top + rowHeight, left(120)),
            row(left(126), top + rowHeight, left(178)),
            row(left(184), top + rowHeight, leftPageRight),
            row(leftPageX, search, leftPageRight),
            // Group, level and order
            row(left(0), filters, left(134)),
            row(left(136), filters, left(220)),
            row(left(222), filters, leftPageRight),
            // Nothing is found
            listArea,
            // Footer
            row(left(50), footer, leftPageRight - scaled(50)),
            row(right(0), footer, rightPageRight - 24),
            row(right(50), footer, rightPageRight - 24),
            row(right(0), footer, right(48)),
            // Unit level
            row(right(0), top, right(54)),
            row(right(54), top, right(82)),
            row(right(82), top, right(110)),
            row(right(110), top, right(150)),
            row(right(150), top, right(178)),
            row(right(178), top, right(206)),
            row(right(206), top, rightPageRight),
            // Lords, name of the second one is the longest
            row(right(0), top, right(86)),
            row(right(90), top, right(200)),
            row(right(204), top, rightPageRight - 10),
        }};
    }

    int scaled(int value) const
    {
        return static_cast<int>(std::lround(value * scale));
    }

    CMqPoint screenSize{};
    double scale{1.0};
    /** Font of all texts except titles. */
    std::string font;
    int rowHeight{};
    CMqPoint windowSize{};
    CMqPoint resourceIconSize{};
    int leftPageX{};
    int leftPageRight{};
    int rightPageX{};
    int rightPageRight{};
    CMqRect listArea{};
    CMqRect cardArea{};
    /** Level of the unit is changed here, stays in place when the card is scrolled. */
    CMqRect levelArea{};
    LabelAreas labelAreas{};
};

/** Updated before the window is created. */
static Layout layout;

static constexpr char textColor[]{"\\c016;012;008;"};
static constexpr char hoverColor[]{"\\c150;040;010;"};
static constexpr char selectedColor[]{"\\c150;010;010;"};
static constexpr char dimColor[]{"\\c096;070;040;"};

static bool contains(const CMqRect& area, const CMqPoint& point)
{
    return point.x >= area.left && point.x < area.right && point.y >= area.top
           && point.y < area.bottom;
}

static CMqRect intersect(const CMqRect& a, const CMqRect& b)
{
    return {(std::max)(a.left, b.left), (std::max)(a.top, b.top), (std::min)(a.right, b.right),
            (std::min)(a.bottom, b.bottom)};
}

/** Returns true if objects of the section are grouped by race. */
static bool isRaceSection(Section section)
{
    return section == Section::Units || section == Section::Lords || section == Section::Evolution
           || section == Section::SpellBook;
}

static bool isKeyDown(int key)
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

static int getTextHeight(const std::string& text, int width)
{
    using namespace game;

    FormattedTextPtr formattedText{};
    IFormattedTextApi::get().getFormattedText(&formattedText);
    const int result = formattedText.data->vftable->getTextHeight(formattedText.data, text.c_str(),
                                                                  width);
    SmartPointerApi::get().createOrFree((SmartPointer*)&formattedText, nullptr);
    return result;
}

static int getTextWidth(const std::string& text)
{
    using namespace game;

    FormattedTextPtr formattedText{};
    IFormattedTextApi::get().getFormattedText(&formattedText);
    const int result = formattedText.data->vftable->getTextWidth(formattedText.data, text.c_str());
    SmartPointerApi::get().createOrFree((SmartPointer*)&formattedText, nullptr);
    return result;
}

/**
 * Text that is drawn with fonts of the game.
 * Images must be created outside of draw methods: the renderer does not register new textures
 * while it draws a frame, see CRendererImplTexturer::AddTexture.
 */
class TextImage
{
public:
    void create(const CMqPoint& newSize)
    {
        using namespace game;

        auto created = static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)));
        CImage2TextApi::get().constructor(created, newSize.x, newSize.y);
        image.reset(created);
        size = newSize;
        text.clear();
    }

    void draw(game::IMqRenderer2* renderer,
              const std::string& value,
              const CMqPoint& position,
              const CMqRect& clip)
    {
        using namespace game;

        if (!image) {
            return;
        }

        if (text != value) {
            text = value;
            CImage2TextApi::get().setText(static_cast<CImage2Text*>(image.get()), text.c_str());
        }

        const CMqPoint offset{};
        image->vftable->render(image.get(), renderer, &position, &offset, &size, &clip);
    }

private:
    ImagePtr image;
    CMqPoint size{};
    std::string text;
};

/** Values with several resources are made smaller until they fit a single row. */
static constexpr int compactLevelsCount{4};

using ResourceIconSet = std::array<ImagePtr, static_cast<std::size_t>(ResourceIcon::Last)>;
/** Icons of usual values for each level, then icons of emphasized ones. */
using ResourceIcons = std::array<ResourceIconSet, compactLevelsCount * 2>;

static int getResourceIconsIndex(int compactLevel, bool emphasized)
{
    return emphasized ? compactLevelsCount + compactLevel : compactLevel;
}

static CMqPoint getResourceIconSize(int iconsIndex)
{
    static constexpr std::array<int, std::tuple_size_v<ResourceIcons>> percents{
        80, 70, 60, 50, 120, 100, 80, 60,
    };

    return {layout.resourceIconSize.x * percents[iconsIndex] / 100,
            layout.resourceIconSize.y * percents[iconsIndex] / 100};
}

static ResourceIcons createResourceIcons()
{
    ResourceIcons icons;
    for (std::size_t i = 0; i < std::tuple_size_v<ResourceIconSet>; ++i) {
        // Values of ResourceIcon start from 1
        const auto name = getResourceImageName(static_cast<ResourceIcon>(i + 1));
        const ImagePtr image{game::AutoDialogApi::get().loadImage(name)};
        std::vector<CMqPoint> sizes;
        for (std::size_t index = 0; index < icons.size(); ++index) {
            sizes.push_back(getResourceIconSize(static_cast<int>(index)));
        }

        const auto scaled = createScaledImages(image.get(), sizes);
        for (std::size_t index = 0; index < icons.size(); ++index) {
            icons[index][i].reset(scaled[index]);
        }
    }

    return icons;
}

/** Images of the window that do not depend on its contents. */
struct WindowImages
{
    WindowImages()
    {
        const auto& autoDialog = game::AutoDialogApi::get();
        frame.reset(autoDialog.loadImage("BORDER_1024"));
        background.reset(autoDialog.loadImage("DLG_CAST_SPELL_BACKGROUND"));
        closeButton.reset(autoDialog.loadImage("DLG_CAST_SPELL_BTN_CLOSE_N"));
        closeButtonHover.reset(autoDialog.loadImage("DLG_CAST_SPELL_BTN_CLOSE_H"));
        resourceIcons = createResourceIcons();
        if (layout.scale > 1.0) {
            enlarge(background);
            enlarge(closeButton);
            enlarge(closeButtonHover);
        }
    }

    /** Border the game draws around its full screen windows. */
    ImagePtr frame;
    ImagePtr background;
    ImagePtr closeButton;
    ImagePtr closeButtonHover;
    ResourceIcons resourceIcons;

private:
    static void enlarge(ImagePtr& image)
    {
        if (!image) {
            return;
        }

        CMqPoint size{};
        image->vftable->getSize(image.get(), &size);
        // Fill is drawn if background could not be scaled
        image.reset(
            createScaledImage(image.get(), {layout.scaled(size.x), layout.scaled(size.y)}, true));
    }
};

/**
 * Returns images for the current layout. It takes a noticeable time to create them, so they are
 * kept until the game exits. They are never destroyed for the same reason as the window,
 * see referenceWindow. There are only two layouts unless size of the screen is changed.
 */
static const WindowImages& getWindowImages()
{
    static std::map<int, const WindowImages*> images;

    auto& result = images[layout.windowSize.x];
    if (!result) {
        result = new WindowImages();
    }

    return *result;
}

/** Font of values with icons, emphasized ones are larger while there is a space for them. */
static std::string getCompactFont(int compactLevel, bool emphasized)
{
    static const std::string smallFont{"\\fSmall;"};
    static const std::string normalFont{"\\fNormal;"};

    if (compactLevel == compactLevelsCount - 1) {
        return smallFont;
    }

    if (emphasized) {
        return compactLevel < 2 ? (layout.font == smallFont ? normalFont : "\\fMedium;")
                                : layout.font;
    }

    return compactLevel < 2 ? layout.font : smallFont;
}

/** Text with resource icons among its characters. */
class IconText
{
public:
    /**
     * Returns the lowest level that is enough to place the text in a single row,
     * compactLevelsCount if there is no such level.
     */
    static int getCompactLevel(const std::string& text,
                               int width,
                               const ResourceIcons& icons,
                               bool emphasized = false)
    {
        if (std::none_of(text.begin(), text.end(), isResourceIcon)) {
            return 0;
        }

        for (int level = 0; level < compactLevelsCount; ++level) {
            IconText measured;
            measured.measureOnly = true;
            measured.create(text, {width, layout.rowHeight}, false, icons, level, emphasized);
            if (!measured.wrapped) {
                return level;
            }
        }

        return compactLevelsCount;
    }

    /** Creates images, returns height of the text. */
    int create(const std::string& text,
               const CMqPoint& maxSize,
               bool center,
               const ResourceIcons& icons,
               int compactLevel = 0,
               bool emphasized = false)
    {
        compactLevel = (std::min)(compactLevel, compactLevelsCount - 1);
        pieces.clear();
        wrapped = false;
        textTop = 0;
        const auto font = getCompactFont(compactLevel, emphasized);
        const std::string start{font + (center ? "\\hC;\\vT;" : "\\hL;\\vT;")};
        if (std::none_of(text.begin(), text.end(), isResourceIcon)) {
            Piece piece{};
            piece.text = start + text;
            const int height = (std::min)(getTextHeight(piece.text, maxSize.x) + 2, maxSize.y);
            piece.image.create({maxSize.x, height});
            pieces.push_back(std::move(piece));
            return height;
        }

        /** Approximate height of the letters. */
        static constexpr int iconShiftBase{16};

        // Specifiers act until the end of the text, each piece needs all of the previous ones
        std::string style{font + "\\hL;\\vT;"};
        const int iconsIndex = getResourceIconsIndex(compactLevel, emphasized);
        const auto iconSize = getResourceIconSize(iconsIndex);
        // Icons of emphasized values can be higher than the text, rows are higher too in this case
        textTop = emphasized ? (std::max)(0, (iconSize.y - iconShiftBase + 1) / 2 + 1) : 0;
        const int fullRowHeight = layout.rowHeight + textTop * 2;
        const int iconGap = compactLevel == compactLevelsCount - 1 ? 2 : 3;
        std::string current{style};
        bool hasText = false;
        // Icon placed before the current text, they are never separated by a new row
        const game::IMqImage2* leadingIcon = nullptr;
        std::size_t rowStart = 0;
        CMqPoint position{};

        const auto endRow = [&]() {
            const int shift = center ? (std::max)(0, (maxSize.x - position.x) / 2) : 0;
            for (; rowStart < pieces.size(); ++rowStart) {
                pieces[rowStart].position.x += shift;
            }

            position = {0, position.y + fullRowHeight};
        };

        const auto addPiece = [&](const game::IMqImage2* icon) {
            if (icon && compactLevel && !current.empty() && current.back() == ' ') {
                current.pop_back();
            }

            const int textWidth = hasText ? getTextWidth(current) + 2 : 0;
            const int leadingWidth = leadingIcon ? iconSize.x + iconGap : 0;
            const int width = leadingWidth + textWidth + (icon ? iconSize.x + iconGap : 0);
            // Icon should be closer to its own value than to the previous one
            const int leadingGap = leadingIcon && position.x > 0 ? iconGap * 2 : 0;
            if (position.x > 0 && position.x + leadingGap + width > maxSize.x) {
                wrapped = true;
                endRow();
            } else {
                position.x += leadingGap;
            }

            const auto addIcon = [&](const game::IMqImage2* image, int x) {
                if (image && !measureOnly) {
                    Piece piece{};
                    piece.icon = image;
                    piece.iconSize = iconSize;
                    // Text is at the top of its row
                    piece.position = {x, position.y + textTop + (iconShiftBase - iconSize.y) / 2};
                    pieces.push_back(std::move(piece));
                }
            };

            addIcon(leadingIcon, position.x);
            leadingIcon = nullptr;
            position.x += leadingWidth;

            if (hasText && !measureOnly) {
                Piece piece{};
                piece.text = current;
                piece.position = {position.x, position.y + textTop};
                piece.image.create({textWidth, layout.rowHeight});
                pieces.push_back(std::move(piece));
            }

            addIcon(icon, position.x + textWidth);
            position.x += width - leadingWidth;
            current = style;
            hasText = false;
        };

        for (std::size_t i = 0; i < text.size(); ++i) {
            const char ch = text[i];
            if (isResourceIcon(ch)) {
                const auto icon = icons[iconsIndex][ch - 1].get();
                const bool beforeValue = i + 1 < text.size() && isValueStart(text[i + 1]);
                if (icon && beforeValue) {
                    addPiece(nullptr);
                    leadingIcon = icon;
                } else if (icon) {
                    addPiece(icon);
                    // Icons separate values well enough
                    if (i + 1 < text.size() && text[i + 1] == ',') {
                        ++i;
                    }
                } else {
                    current += beforeValue ? "" : " ";
                    current += getResourceName(static_cast<ResourceIcon>(ch));
                    current += beforeValue ? " " : "";
                    hasText = true;
                }
            } else if (leadingIcon && ch == ',') {
                // Icons separate values well enough
                addPiece(nullptr);
            } else if (ch == '\n') {
                addPiece(nullptr);
                endRow();
            } else if (ch == '\\' && i + 1 < text.size()) {
                // Color has three values
                std::size_t end = i;
                for (int count = text[i + 1] == 'c' ? 3 : 1; count && end != std::string::npos;
                     --count) {
                    end = text.find(';', end + 1);
                }

                end = end == std::string::npos ? text.size() - 1 : end;
                const auto specifier = text.substr(i, end - i + 1);
                style += specifier;
                current += specifier;
                i = end;
            } else if (ch != ' ' || hasText) {
                current += ch;
                hasText = true;
            }
        }

        addPiece(nullptr);
        endRow();
        return (std::min)(position.y, maxSize.y);
    }

    /** Returns position of the text inside of its row. */
    int getTextTop() const
    {
        return textTop;
    }

    void draw(game::IMqRenderer2* renderer, const CMqPoint& start, const CMqRect& clip)
    {
        for (auto& piece : pieces) {
            const CMqPoint position{start.x + piece.position.x, start.y + piece.position.y};
            if (piece.icon) {
                const CMqPoint offset{};
                piece.icon->vftable->render(piece.icon, renderer, &position, &offset,
                                            &piece.iconSize, &clip);
            } else {
                piece.image.draw(renderer, piece.text, position, clip);
            }
        }
    }

private:
    struct Piece
    {
        std::string text;
        TextImage image;
        const game::IMqImage2* icon;
        CMqPoint iconSize;
        CMqPoint position;
    };

    std::vector<Piece> pieces;
    int textTop{};
    bool measureOnly{};
    /** Text did not fit a single row. */
    bool wrapped{};
};

/** Rectangle of a single color, draws any size up to the size it was created with. */
class FillImage
{
public:
    void create(const CMqPoint& size, const game::Color& color)
    {
        using namespace game;

        auto created = static_cast<CImage2Fill*>(Memory::get().allocate(sizeof(CImage2Fill)));
        CImage2FillApi::get().constructor(created, size.x, size.y);
        CImage2FillApi::get().setColor(created, &color);
        image.reset(created);
    }

    void draw(game::IMqRenderer2* renderer, const CMqRect& area)
    {
        const CMqPoint size{area.right - area.left, area.bottom - area.top};
        if (!image || size.x <= 0 || size.y <= 0) {
            return;
        }

        const CMqPoint position{area.left, area.top};
        const CMqPoint offset{};
        image->vftable->render(image.get(), renderer, &position, &offset, &size, &area);
    }

private:
    ImagePtr image;
};

/** Scroll position in pixels that moves smoothly to the target. */
class SmoothScroll
{
public:
    void setSizes(int newContent, int newView)
    {
        content = newContent;
        view = newView;
        target = std::clamp(target, 0.0, limit());
        position = std::clamp(position, 0.0, limit());
    }

    void scrollBy(double pixels)
    {
        target = std::clamp(target + pixels, 0.0, limit());
    }

    /** Moves without animation. */
    void jumpTo(double value)
    {
        target = std::clamp(value, 0.0, limit());
        position = target;
    }

    void reset()
    {
        target = 0;
        position = 0;
    }

    void showRange(int top, int bottom)
    {
        if (top < target) {
            target = top;
        } else if (bottom > target + view) {
            target = bottom - view;
        }

        target = std::clamp(target, 0.0, limit());
    }

    void update(double seconds)
    {
        static constexpr double speed{16.0};

        position += (target - position) * (1.0 - std::exp(-speed * seconds));
        if (std::abs(target - position) < 0.5) {
            position = target;
        }
    }

    int get() const
    {
        return static_cast<int>(std::lround(position));
    }

    double limit() const
    {
        return (std::max)(0, content - view);
    }

    int getContent() const
    {
        return content;
    }

private:
    double position{};
    double target{};
    int content{};
    int view{};
};

/** Draws scroll bar and handles its dragging. */
struct ScrollBar
{
    static constexpr int minThumbSize{24};

    void create(int height)
    {
        track.create({scrollBarWidth, height}, game::Color{150, 122, 84});
        thumb.create({scrollBarWidth, height}, game::Color{84, 48, 22});
    }

    int thumbSize(const SmoothScroll& scroll) const
    {
        const int height = area.bottom - area.top;
        const int content = (std::max)(1, scroll.getContent());
        return std::clamp(height * height / content, minThumbSize, height);
    }

    int thumbTop(const SmoothScroll& scroll) const
    {
        const int range = area.bottom - area.top - thumbSize(scroll);
        return area.top
               + (scroll.limit() > 0 ? static_cast<int>(range * scroll.get() / scroll.limit()) : 0);
    }

    void drag(SmoothScroll& scroll, int y) const
    {
        const int range = area.bottom - area.top - thumbSize(scroll);
        if (range > 0) {
            scroll.jumpTo(scroll.limit() * (y - grabOffset - area.top) / range);
        }
    }

    void draw(game::IMqRenderer2* renderer, const SmoothScroll& scroll)
    {
        if (scroll.limit() <= 0) {
            return;
        }

        track.draw(renderer, area);
        const int top = thumbTop(scroll);
        thumb.draw(renderer, {area.left, top, area.right, top + thumbSize(scroll)});
    }

    /** Screen position, updated each frame. */
    CMqRect area{};
    int grabOffset{};
    bool dragged{};
    FillImage track;
    FillImage thumb;
};

struct SectionState
{
    enum class Order
    {
        Name,
        Id,
        Level,
        Count,
    };

    std::vector<ReferenceEntry> entries;
    bool loaded{};
    /** Indexes of entries accepted by filters. */
    std::vector<std::size_t> visible;
    std::string search;
    int group{-1};
    bool groupUsed{};
    int level{-1};
    Order order{Order::Name};
    SmoothScroll scroll;
    game::CMidgardID selected{game::emptyId};
};

class ReferenceWindow
{
public:
    ReferenceWindow()
    {
        backgroundFill.create(layout.windowSize, game::Color{196, 170, 128});
        searchFill.create({layout.leftPageRight - layout.leftPageX, layout.rowHeight},
                          game::Color{206, 184, 146});
        levelFill.create({layout.scaled(40), layout.rowHeight}, game::Color{206, 184, 146});
        lordFill.create({layout.scaled(110), layout.rowHeight}, game::Color{206, 184, 146});
        underline.create({layout.windowSize.x, 1}, game::Color{140, 20, 10});
        tooltipFill.create({layout.scaled(tooltipWidth),
                            layout.scaled(tooltipMaxHeight) + 2 * tooltipMargin},
                           game::Color{226, 206, 168});
        tooltip.create({getTooltipTextWidth(), layout.scaled(tooltipMaxHeight)});
        listBar.create(layout.listArea.bottom - layout.listArea.top);
        cardBar.create(layout.cardArea.bottom - layout.cardArea.top);

        for (std::size_t i = 0; i < labels.size(); ++i) {
            const auto& area = layout.labelAreas[i];
            labels[i].create({area.right - area.left, area.bottom - area.top});
        }

        lineFill.create({layout.windowSize.x, layout.windowSize.y}, game::Color{150, 122, 84});
        treeFill.create({layout.windowSize.x, layout.windowSize.y}, game::Color{104, 66, 30});
        rows.resize((layout.listArea.bottom - layout.listArea.top) / layout.rowHeight + 3);
        for (auto& row : rows) {
            row.create({rowTextWidth, layout.rowHeight});
        }

        previousTime = std::chrono::steady_clock::now();
        // The card stays where it was when the window was closed
        const auto previousScroll = cardScroll;
        openSection(current);
        cardScroll = previousScroll;
    }

    void draw(game::IMqRenderer2* renderer, const CMqRect& screen)
    {
        if (!isLayoutActual(screen)) {
            // Images can not be created here, the window is created again on the next input event
            return;
        }

        this->renderer = renderer;
        hint.clear();
        tooltipCell = nullptr;
        origin = {screen.left + (screen.right - screen.left - layout.windowSize.x) / 2,
                  screen.top + (screen.bottom - screen.top - layout.windowSize.y) / 2};
        hitAreas.clear();

        const auto now = std::chrono::steady_clock::now();
        const std::chrono::duration<double> elapsed{now - previousTime};
        previousTime = now;
        const double seconds = (std::min)(elapsed.count(), 0.1);
        state().scroll.update(seconds);
        cardScroll.update(seconds);

        const CMqRect window = toScreen({0, 0, layout.windowSize.x, layout.windowSize.y});
        // The game draws border by itself when there is no place for ours
        if (images.frame && window.top - screen.top >= frameWidth) {
            drawFrame(window);
        }

        if (images.background) {
            drawImage(images.background.get(), {window.left, window.top}, window);
        } else {
            backgroundFill.draw(renderer, window);
        }

        drawSections();
        drawFilters();
        if (picker != Picker::None) {
            drawPicker();
        } else {
            drawList();
        }

        drawUnitLevel();
        drawLords();
        drawCard();
        drawFooter();
        drawTooltip();
    }

    /** Returns false if size of the screen has changed since the window was created. */
    static bool isLayoutActual(const CMqRect& screen)
    {
        return layout.screenSize.x == screen.right - screen.left
               && layout.screenSize.y == screen.bottom - screen.top;
    }

    /**
     * Game converts wheel rotations to the arrow keys.
     * Unlike real key presses they do not have a scan code.
     */
    static bool isWheel(std::uint32_t message, int key, std::uint32_t lParam)
    {
        const auto scanCode = (lParam >> 16) & 0xff;
        return message == WM_MOUSEWHEEL || ((key == VK_UP || key == VK_DOWN) && !scanCode);
    }

    /** Returns false if the window should be closed. */
    bool handleKey(std::uint32_t message, int key, std::uint32_t lParam)
    {
        if (isWheel(message, key, lParam)) {
            handleWheel(key == VK_UP ? -1 : 1);
            return true;
        }

        const bool ctrl = isKeyDown(VK_CONTROL);
        if (ctrl && !isKeyDown(VK_MENU)) {
            if (key == 'C') {
                copySelected(isKeyDown(VK_SHIFT));
            } else if (key == 'V') {
                pasteSearch();
            }

            return true;
        }

        if (handleLevelInput(key)) {
            return true;
        }

        switch (key) {
        case VK_ESCAPE:
            if (picker != Picker::None) {
                picker = Picker::None;
                return true;
            }

            if (!state().search.empty()) {
                setSearch({});
                return true;
            }
            return false;
        case VK_BACK: {
            auto search = state().search;
            if (!search.empty()) {
                search.pop_back();
                setSearch(search);
            } else {
                goBack();
            }
            return true;
        }
        case VK_TAB: {
            const int count = static_cast<int>(Section::Count);
            const int step = isKeyDown(VK_SHIFT) ? count - 1 : 1;
            openSection(static_cast<Section>((static_cast<int>(current) + step) % count));
            return true;
        }
        case VK_UP:
            moveSelection(-1);
            return true;
        case VK_DOWN:
            moveSelection(1);
            return true;
        case VK_PRIOR:
            state().scroll.scrollBy(layout.listArea.top - layout.listArea.bottom
                                    + layout.rowHeight);
            return true;
        case VK_NEXT:
            state().scroll.scrollBy(layout.listArea.bottom - layout.listArea.top
                                    - layout.rowHeight);
            return true;
        case VK_HOME:
            state().scroll.scrollBy(-state().scroll.limit());
            return true;
        case VK_END:
            state().scroll.scrollBy(state().scroll.limit());
            return true;
        case VK_LEFT:
        case VK_RIGHT: {
            const int step = isKeyDown(VK_SHIFT) ? 5 : 1;
            changeUnitLevel(key == VK_LEFT ? -step : step);
            return true;
        }
        }

        handleText(key, lParam);
        return true;
    }

    /** Returns false if the window should be closed. */
    bool handleMouse(std::uint32_t button, const CMqPoint& point)
    {
        mouse = point;
        if (button == WM_LBUTTONUP) {
            listBar.dragged = false;
            cardBar.dragged = false;
            return true;
        }

        if (button == WM_LBUTTONDOWN
            && (grabScrollBar(listBar, activeListScroll()) || grabScrollBar(cardBar, cardScroll))) {
            return true;
        }

        if (button != WM_LBUTTONDOWN && button != WM_RBUTTONDOWN) {
            return true;
        }

        levelInput = false;
        for (auto it = hitAreas.rbegin(); it != hitAreas.rend(); ++it) {
            if (!contains(it->area, point)) {
                continue;
            }

            // Areas are changed by the handler
            const auto handler = button == WM_LBUTTONDOWN ? it->onLeftClick : it->onRightClick;
            if (handler) {
                handler();
            }
            break;
        }

        return !closeRequested;
    }

    void handleMouseMove(const CMqPoint& point)
    {
        mouse = point;
        if (listBar.dragged) {
            listBar.drag(activeListScroll(), point.y);
        } else if (cardBar.dragged) {
            cardBar.drag(cardScroll, point.y);
        }
    }

private:
    using Handler = std::function<void()>;

    struct HitArea
    {
        CMqRect area;
        Handler onLeftClick;
        Handler onRightClick;
    };

    enum class Picker
    {
        None,
        Group,
        Level,
    };

    // The renderer does not create textures larger than 1152 pixels
    static constexpr int maxTextHeight{1000};

    struct PictureView
    {
        ImagePtr image;
        IconText caption;
        TextImage name;
        /** Position relative to the line. */
        CMqPoint position;
        CMqPoint size;
        int captionHeight;
        int nameHeight;
    };

    struct TreeNodeView
    {
        ImagePtr image;
        TextImage name;
        /** Name of the unit, long words are cut if there is no space for them. */
        std::string text;
        /** Positions relative to the line. */
        CMqRect nameArea;
        CMqRect imageArea;
        /** Top of the tree level, names can be lower. */
        int top;
    };

    struct CellView
    {
        TextImage image;
        /** Position relative to the line. */
        CMqRect area;
        int textWidth;
        int tooltipHeight;
    };

    /** Columns are the same in all tables of the card if there is enough space. */
    struct CellColumns
    {
        std::string font;
        std::vector<int> widths;
    };

    struct CardLineView
    {
        int top;
        int height;
        TextImage image;
        /** Second column. */
        IconText value;
        std::vector<PictureView> pictures;
        std::vector<TreeNodeView> tree;
        std::string treeFont;
        std::vector<CellView> cells;
        std::string cellFont;
        ImagePtr icon;
        int valueColumn;
        /** Not zero if the value is below its label. */
        int valueTop;
        /** Label is at the same height as the text of its value. */
        int labelTop;
    };

    struct HistoryEntry
    {
        Section section;
        game::CMidgardID id;
    };

    SectionState& state()
    {
        return states[static_cast<std::size_t>(current)];
    }

    SmoothScroll& activeListScroll()
    {
        return picker == Picker::None ? state().scroll : pickerScroll;
    }

    CMqRect toScreen(const CMqRect& area) const
    {
        return {area.left + origin.x, area.top + origin.y, area.right + origin.x,
                area.bottom + origin.y};
    }

    void drawImage(game::IMqImage2* image, const CMqPoint& position, const CMqRect& clip)
    {
        CMqPoint size{};
        image->vftable->getSize(image, &size);
        const CMqPoint offset{};
        image->vftable->render(image, renderer, &position, &offset, &size, &clip);
    }

    /** Border image has a hole for 800x600 window, its middle parts are repeated for larger ones.
     */
    void drawFrame(const CMqRect& window)
    {
        // Positions inside of the border image
        static constexpr CMqRect outer{framePosition.x - frameWidth, framePosition.y - frameWidth,
                                       framePosition.x + bookSize.x + frameWidth,
                                       framePosition.y + bookSize.y + frameWidth};
        static constexpr int cornerSize{200};
        /** Half size of the gem in the middle of horizontal parts. */
        static constexpr int gemSize{30};
        static constexpr int tileSize{150};

        const CMqRect area{window.left - frameWidth, window.top - frameWidth,
                           window.right + frameWidth, window.bottom + frameWidth};
        const CMqRect strips[]{{area.left, area.top, area.right, window.top},
                               {area.left, window.bottom, area.right, area.bottom},
                               {area.left, window.top, window.left, window.bottom},
                               {window.right, window.top, area.right, window.bottom}};
        for (int i = 0; i < 4; ++i) {
            const auto& strip = strips[i];
            const bool horizontal = i < 2;
            // Start position of the image where its strip has the same position as ours
            const CMqPoint start{i == 3 ? area.right - outer.right : area.left - outer.left,
                                 i == 1 ? area.bottom - outer.bottom : area.top - outer.top};
            const int size = horizontal ? area.right - area.left : area.bottom - area.top;
            const int imageSize = horizontal ? outer.right - outer.left : outer.bottom - outer.top;

            // Draws part of the image strip, positions are relative to the beginning of the strip
            const auto drawPart = [&](int from, int to, int partSize) {
                const int shift = to - from;
                const CMqPoint position{start.x + (horizontal ? shift : 0),
                                        start.y + (horizontal ? 0 : shift)};
                const CMqRect part = horizontal ? CMqRect{area.left + to, strip.top,
                                                          area.left + to + partSize, strip.bottom}
                                                : CMqRect{strip.left, area.top + to, strip.right,
                                                          area.top + to + partSize};
                drawImage(images.frame.get(), position, intersect(part, strip));
            };

            if (size == imageSize) {
                drawPart(0, 0, size);
                continue;
            }

            for (int to = cornerSize; to < size - cornerSize; to += tileSize) {
                drawPart(cornerSize, to, tileSize);
            }

            drawPart(0, 0, cornerSize);
            drawPart(imageSize - cornerSize, size - cornerSize, cornerSize);
            if (horizontal) {
                drawPart(imageSize / 2 - gemSize, size / 2 - gemSize, 2 * gemSize);
            }
        }
    }

    void drawLabel(Label label, const std::string& text)
    {
        const auto index = static_cast<std::size_t>(label);
        const auto screen = toScreen(layout.labelAreas[index]);
        labels[index].draw(renderer, text, {screen.left, screen.top}, screen);
    }

    void addHitArea(const CMqRect& screenArea, Handler onLeftClick, Handler onRightClick = {})
    {
        hitAreas.push_back({screenArea, std::move(onLeftClick), std::move(onRightClick)});
    }

    /** Draws clickable text. */
    void drawLink(Label label,
                  const std::string& text,
                  Handler onClick,
                  bool selected = false,
                  const char* alignment = "\\hL;")
    {
        const auto screen = toScreen(layout.labelAreas[static_cast<std::size_t>(label)]);
        const char* color = selected                  ? selectedColor
                            : contains(screen, mouse) ? hoverColor
                                                      : textColor;
        drawLabel(label, fmt::format(layout.font + "\\vC;{:s}{:s}{:s}", alignment, color, text));
        addHitArea(screen, std::move(onClick));
    }

    void drawSections()
    {
        for (int i = 0; i < static_cast<int>(Section::Count); ++i) {
            const auto section = static_cast<Section>(i);
            drawLink(
                static_cast<Label>(static_cast<int>(Label::Section) + i),
                getReferenceText(static_cast<Text>(static_cast<int>(Text::Units) + i)),
                [this, section]() { openSection(section); }, section == current, "\\hC;");
        }
    }

    void drawFilters()
    {
        auto& section = state();

        searchFill.draw(renderer, toScreen(layout.labelAreas[static_cast<int>(Label::Search)]));
        const bool caret = (GetTickCount() / 500) % 2 == 0;
        drawLabel(Label::Search, fmt::format(layout.font + "\\vC;{:s} {:s}: {:s}{:s}{:s}", dimColor,
                                             getReferenceText(Text::Search), textColor,
                                             section.search, caret ? "_" : " "));

        const auto togglePicker = [this](Picker value) {
            picker = picker == value ? Picker::None : value;
            pickerScroll.reset();
        };

        const Text groupLabel = isRaceSection(current) ? Text::Race : Text::Category;
        const std::string group = section.groupUsed ? getReferenceGroupName(current, section.group)
                                                    : getReferenceText(Text::All);
        drawLink(
            Label::Group, fmt::format("{:s}: {:s}", getReferenceText(groupLabel), group),
            [togglePicker]() { togglePicker(Picker::Group); }, picker == Picker::Group);

        const std::string level = section.level >= 0 ? std::to_string(section.level)
                                                     : getReferenceText(Text::All);
        drawLink(
            Label::Level, fmt::format("{:s}: {:s}", getReferenceText(Text::Level), level),
            [togglePicker]() { togglePicker(Picker::Level); }, picker == Picker::Level);

        const auto orderText = static_cast<Text>(static_cast<int>(Text::SortByName)
                                                 + static_cast<int>(section.order));
        drawLink(
            Label::Order, getReferenceText(orderText),
            [this]() {
                auto& section = state();
                section.order = static_cast<SectionState::Order>(
                    (static_cast<int>(section.order) + 1)
                    % static_cast<int>(SectionState::Order::Count));
                updateVisible();
            },
            false, "\\hR;");
    }

    /** Draws visible rows and calls handler for each of them. */
    template <typename GetText, typename IsSelected, typename OnClick, typename OnRightClick>
    void drawRows(SmoothScroll& scroll,
                  int count,
                  GetText getText,
                  IsSelected isSelected,
                  OnClick onClick,
                  OnRightClick onRightClick)
    {
        const auto area = toScreen(layout.listArea);
        scroll.setSizes(count * layout.rowHeight, area.bottom - area.top);

        const int position = scroll.get();
        const int first = position / layout.rowHeight;
        const int last = (std::min)(count - 1,
                                    (position + area.bottom - area.top) / layout.rowHeight);
        for (int i = first; i <= last; ++i) {
            const int top = area.top + i * layout.rowHeight - position;
            const CMqRect row{area.left, top, area.right, top + layout.rowHeight};
            const CMqRect visibleRow = intersect(row, area);

            const char* color = isSelected(i)                 ? selectedColor
                                : contains(visibleRow, mouse) ? hoverColor
                                                              : textColor;
            rows[i % rows.size()].draw(renderer,
                                       fmt::format(layout.font + "\\vC;\\hL;{:s}{:s}", color,
                                                   getText(i)),
                                       {row.left, row.top}, area);
            addHitArea(
                visibleRow, [onClick, i]() { onClick(i); },
                [onRightClick, i]() { onRightClick(i); });
        }

        listBar.area = {area.right + 4, area.top, area.right + 4 + scrollBarWidth, area.bottom};
        listBar.draw(renderer, scroll);
    }

    void drawList()
    {
        auto& section = state();
        const auto getEntry = [&section](int row) -> const ReferenceEntry& {
            return section.entries[section.visible[row]];
        };

        drawRows(
            section.scroll, static_cast<int>(section.visible.size()),
            [&](int row) {
                const auto& entry = getEntry(row);
                const std::string name = entry.name.empty() ? getReferenceText(Text::NoName)
                                                            : entry.name;
                std::string details{entry.type};
                if (details.empty() && entry.level > 0) {
                    details = fmt::format("{:s} {:d}", getReferenceText(Text::LevelShort),
                                          entry.level);
                }

                if (!details.empty()) {
                    details = " [" + details + "]";
                }

                return name + details;
            },
            [&](int row) { return getEntry(row).id == section.selected; },
            [this](int row) {
                auto& section = state();
                select(section.entries[section.visible[row]].id);
            },
            [this](int row) {
                auto& section = state();
                copy(section.entries[section.visible[row]].idText);
            });

        if (section.visible.empty()) {
            drawLabel(Label::Nothing, fmt::format(layout.font + "\\hC;\\vC;{:s}{:s}", dimColor,
                                                  getReferenceText(Text::Nothing)));
        }
    }

    void drawPicker()
    {
        const auto values = getPickerValues();
        const auto& section = state();
        const bool isGroup = picker == Picker::Group;

        drawRows(
            pickerScroll, static_cast<int>(values.size()) + 1,
            [&](int row) {
                return row == 0 ? std::string{getReferenceText(Text::All)} : values[row - 1].second;
            },
            [&](int row) {
                if (row == 0) {
                    return isGroup ? !section.groupUsed : section.level < 0;
                }

                const int value = values[row - 1].first;
                return isGroup ? section.groupUsed && section.group == value
                               : section.level == value;
            },
            [this, values, isGroup](int row) {
                auto& section = state();
                if (isGroup) {
                    section.groupUsed = row != 0;
                    section.group = row ? values[row - 1].first : -1;
                } else {
                    section.level = row ? values[row - 1].first : -1;
                }

                picker = Picker::None;
                updateVisible();
            },
            [](int) {});
    }

    std::vector<std::pair<int, std::string>> getPickerValues()
    {
        std::set<int> unique;
        for (const auto& entry : state().entries) {
            unique.insert(picker == Picker::Group ? entry.group : entry.level);
        }

        std::vector<std::pair<int, std::string>> result;
        for (const int value : unique) {
            result.emplace_back(value, picker == Picker::Group
                                           ? getReferenceGroupName(current, value)
                                           : std::to_string(value));
        }

        if (picker == Picker::Group) {
            std::stable_sort(result.begin(), result.end(),
                             [](const auto& a, const auto& b) { return a.second < b.second; });
        }

        return result;
    }

    CMqRect getCardArea() const
    {
        auto area = layout.cardArea;
        if (card.baseLevel > 0 || !card.lords.empty()) {
            area.top += (layout.rowHeight + 4);
        }

        return toScreen(area);
    }

    void drawUnitLevel()
    {
        if (card.baseLevel <= 0) {
            return;
        }

        drawLabel(Label::UnitLevel, fmt::format(layout.font + "\\vC;{:s}{:s}:", dimColor,
                                                getReferenceText(Text::Level)));

        const auto drawStep = [this](Label label, int step) {
            drawLink(
                label, fmt::format("{:+d}", step), [this, step]() { changeUnitLevel(step); }, false,
                "\\hC;");
        };

        drawStep(Label::UnitLevelMinus5, -5);
        drawStep(Label::UnitLevelMinus1, -1);
        drawStep(Label::UnitLevelPlus1, 1);
        drawStep(Label::UnitLevelPlus5, 5);

        const bool caret = levelInput && (GetTickCount() / 500) % 2 == 0;
        levelFill.draw(renderer,
                       toScreen(layout.labelAreas[static_cast<int>(Label::UnitLevelValue)]));
        drawLink(
            Label::UnitLevelValue,
            (levelInput ? levelText : std::to_string(card.level)) + (caret ? "_" : ""),
            [this]() {
                levelInput = true;
                levelText.clear();
            },
            true, "\\hC;");

        drawLink(
            Label::UnitLevelBase,
            fmt::format("{:s}: {:d}", getReferenceText(Text::BaseLevel), card.baseLevel),
            [this]() { setUnitLevel(0); }, false, "\\hR;");
    }

    void drawLords()
    {
        for (int i = 0; i < (std::min)(static_cast<int>(card.lords.size()), lordsCount); ++i) {
            const auto label = static_cast<Label>(static_cast<int>(Label::Lord) + i);
            const auto category = card.lords[i].category;
            lordFill.draw(renderer, toScreen(layout.labelAreas[static_cast<int>(label)]));
            drawLink(
                label, card.lords[i].name,
                [this, category]() {
                    lord = category;
                    updateCard(false);
                },
                category == card.lord, "\\hC;");
        }
    }

    void setUnitLevel(int level)
    {
        unitLevel = level > card.baseLevel ? level : 0;
        updateCard(false);
        if (unitLevel) {
            // Card limits level to the maximum allowed in the game
            unitLevel = card.level;
        }
    }

    void changeUnitLevel(int step)
    {
        if (card.baseLevel > 0) {
            setUnitLevel(card.level + step);
        }
    }

    /** Returns true if the key is used by the level field. */
    bool handleLevelInput(int key)
    {
        if (!levelInput) {
            return false;
        }

        int digit = -1;
        if (key >= '0' && key <= '9') {
            digit = key - '0';
        } else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
            digit = key - VK_NUMPAD0;
        }

        if (digit >= 0) {
            if (levelText.size() < 3) {
                levelText += static_cast<char>('0' + digit);
            }
        } else if (key == VK_BACK) {
            if (!levelText.empty()) {
                levelText.pop_back();
            }
        } else {
            levelInput = false;
            return key == VK_RETURN || key == VK_ESCAPE;
        }

        setUnitLevel(levelText.empty() ? 0 : std::stoi(levelText));
        return true;
    }

    void drawPictures(CardLineView& view,
                      const ReferenceLine& line,
                      const CMqPoint& position,
                      const CMqRect& area)
    {
        for (std::size_t i = 0; i < view.pictures.size(); ++i) {
            auto& picture = view.pictures[i];
            const auto& info = line.pictures[i];
            const int left = position.x + picture.position.x;
            const int top = position.y + picture.position.y;
            const int imageTop = top + picture.captionHeight;
            const int nameTop = imageTop + picture.size.y;
            const CMqRect pictureArea = intersect({left, top, left + picture.size.x,
                                                   nameTop + picture.nameHeight},
                                                  area);

            const bool hovered = contains(pictureArea, mouse);
            picture.caption.draw(renderer, {left, top}, area);
            picture.name.draw(renderer,
                              layout.font + "\\hC;\\vT;"
                                  + ((hovered ? hoverColor : textColor) + info.name),
                              {left, nameTop}, area);
            if (picture.image) {
                CMqPoint size{};
                picture.image->vftable->getSize(picture.image.get(), &size);
                drawImage(picture.image.get(), {left + (picture.size.x - size.x) / 2, imageTop},
                          area);
            }

            const auto id = info.id;
            const auto name = info.name;
            addHitArea(pictureArea, [this, id]() { openLink(id); }, [this, name]() { copy(name); });
        }
    }

    void drawTree(CardLineView& view,
                  const ReferenceLine& line,
                  const CMqPoint& position,
                  const CMqRect& area)
    {
        static constexpr int lineWidth{3};

        const auto move = [&position](const CMqRect& rect) {
            return CMqRect{rect.left + position.x, rect.top + position.y, rect.right + position.x,
                           rect.bottom + position.y};
        };
        const auto drawLine = [&](const CMqRect& rect) {
            treeFill.draw(renderer, intersect(move(rect), area));
        };

        for (std::size_t i = 0; i < view.tree.size(); ++i) {
            const int parent = line.tree[i].parent;
            if (parent < 0) {
                continue;
            }

            const auto& from = view.tree[parent].imageArea;
            const auto& to = view.tree[i].imageArea;
            const int fromX = (from.left + from.right) / 2;
            const int toX = (to.left + to.right) / 2;
            const int middle = view.tree[i].top - treeGap / 2;
            drawLine({fromX, from.bottom, fromX + lineWidth, middle});
            drawLine({(std::min)(fromX, toX), middle, (std::max)(fromX, toX) + lineWidth,
                      middle + lineWidth});
            drawLine({toX, middle, toX + lineWidth, view.tree[i].nameArea.top});
        }

        for (std::size_t i = 0; i < view.tree.size(); ++i) {
            auto& node = view.tree[i];
            const auto& info = line.tree[i];
            const auto nameArea = move(node.nameArea);
            const auto imageArea = move(node.imageArea);
            const CMqRect nodeArea = intersect({imageArea.left, nameArea.top, imageArea.right,
                                                imageArea.bottom},
                                               area);
            const bool hovered = contains(nodeArea, mouse);
            if (hovered) {
                const bool cut = node.text != info.name;
                hint = cut ? info.name : info.hint;
                if (cut && !info.hint.empty()) {
                    hint += " - " + info.hint;
                }
            }

            node.name.draw(renderer,
                           view.treeFont + "\\hC;\\vB;" + (hovered ? hoverColor : textColor)
                               + node.text,
                           {nameArea.left, nameArea.top}, area);
            treeFill.draw(renderer, intersect(imageArea, area));
            if (node.image) {
                drawImage(node.image.get(),
                          {imageArea.left + treeBorder, imageArea.top + treeBorder}, area);
            }

            const auto id = info.id;
            const auto name = info.name;
            addHitArea(nodeArea, [this, id]() { openLink(id); }, [this, name]() { copy(name); });
        }
    }

    void drawCells(CardLineView& view,
                   const ReferenceLine& line,
                   const CMqPoint& position,
                   const CMqRect& area)
    {
        for (std::size_t i = 0; i < view.cells.size(); ++i) {
            auto& cell = view.cells[i];
            const auto& info = line.cells[i];
            const int left = position.x + cell.area.left;
            const int top = position.y + cell.area.top;
            const int bottom = position.y + cell.area.bottom;
            const auto cellArea = intersect({left, top, position.x + cell.area.right, bottom},
                                            area);
            cell.image.draw(renderer, view.cellFont + "\\hL;\\vT;" + info.text, {left, top}, area);
            if (contains(cellArea, mouse)) {
                underline.draw(renderer,
                               intersect({left, bottom - 1, left + cell.textWidth, bottom}, area));
                tooltipCell = &info;
                tooltipHeight = cell.tooltipHeight;
            }

            const auto link = info.link;
            const auto copyText = info.copyText;
            addHitArea(
                cellArea,
                [this, link]() {
                    if (link != game::emptyId) {
                        openLink(link);
                    }
                },
                [this, copyText]() { copy(copyText); });
        }
    }

    static int getTooltipTextWidth()
    {
        return layout.scaled(tooltipWidth) - 2 * tooltipMargin;
    }

    static std::string getTooltipText(const ReferenceCell& cell)
    {
        return layout.font + "\\hL;\\vT;" + cell.details;
    }

    void drawTooltip()
    {
        static constexpr int border{2};
        static constexpr CMqPoint mouseOffset{28, 24};

        if (!tooltipCell || cardBar.dragged || listBar.dragged) {
            return;
        }

        const auto window = toScreen({0, 0, layout.windowSize.x, layout.windowSize.y});
        const int width = layout.scaled(tooltipWidth);
        const int height = tooltipHeight + 2 * tooltipMargin;
        const int left = (std::min)(mouse.x + mouseOffset.x, window.right - width);
        int top = mouse.y + mouseOffset.y;
        if (top + height > window.bottom) {
            top = mouse.y - height - border;
        }

        const CMqRect area{left, top, left + width, top + height};
        treeFill.draw(renderer, area);
        tooltipFill.draw(renderer, {area.left + border, area.top + border, area.right - border,
                                    area.bottom - border});
        tooltip.draw(renderer, getTooltipText(*tooltipCell),
                     {area.left + tooltipMargin, area.top + tooltipMargin}, area);
    }

    void drawCard()
    {
        const auto area = getCardArea();
        cardScroll.setSizes(cardHeight, area.bottom - area.top);
        const int shift = area.top - cardScroll.get();

        if (cardImage && shift + cardImageHeight > area.top) {
            drawImage(cardImage.get(), {area.left, shift}, area);
        }

        for (std::size_t i = 0; i < cardViews.size(); ++i) {
            auto& view = cardViews[i];
            const int top = shift + view.top;
            if (view.icon) {
                drawImage(view.icon.get(), {area.left, top}, area);
            }

            if (top + view.height <= area.top || top >= area.bottom || view.height == 0) {
                continue;
            }

            const auto& line = card.lines[i];
            const int left = area.left + line.indent;
            if (line.separator) {
                const int middle = top + view.height / 2;
                lineFill.draw(renderer,
                              intersect({area.left, middle, area.right, middle + 1}, area));
                continue;
            }

            if (!view.tree.empty()) {
                drawTree(view, line, {left, top}, area);
                continue;
            }

            if (!view.cells.empty()) {
                drawCells(view, line, {left, top}, area);
                continue;
            }

            if (!view.pictures.empty()) {
                drawPictures(view, line, {left, top}, area);
                continue;
            }

            const CMqRect lineArea = intersect({left, top, area.right, top + view.height}, area);
            const bool isLink = line.link != game::emptyId;
            view.image.draw(renderer, line.text, {left, top + view.labelTop}, area);
            if (!line.value.empty()) {
                view.value.draw(renderer, {left + view.valueColumn, top + view.valueTop},
                                area);
            }

            if (isLink && contains(lineArea, mouse)) {
                const int bottom = top + view.height;
                underline.draw(renderer,
                               intersect({left, bottom - 1, left + linkUnderlineWidth, bottom},
                                         area));
            }

            const auto copyText = line.copyText;
            const auto link = line.link;
            addHitArea(
                lineArea,
                [this, isLink, link]() {
                    if (isLink) {
                        openLink(link);
                    }
                },
                [this, copyText]() { copy(copyText); });
        }

        cardBar.area = {area.right + 4, area.top, area.right + 4 + scrollBarWidth, area.bottom};
        cardBar.draw(renderer, cardScroll);
    }

    void drawFooter()
    {
        drawLabel(Label::Shown, fmt::format(layout.font + "\\vC;\\hC;{:s}{:s}: {:d} / {:d}",
                                            dimColor, getReferenceText(Text::Shown),
                                            state().visible.size(), state().entries.size()));

        const bool showStatus = GetTickCount() - statusTime < statusDuration && !status.empty();
        drawLabel(history.empty() ? Label::Hint : Label::ShortHint,
                  fmt::format(layout.font + "\\vC;\\hR;{:s}{:s}",
                              showStatus ? selectedColor : dimColor,
                              showStatus     ? status
                              : hint.empty() ? getReferenceText(Text::Hint)
                                             : hint));

        if (!history.empty()) {
            drawLink(Label::Back, fmt::format("< {:s}", getReferenceText(Text::Back)),
                     [this]() { goBack(); });
        }

        const CMqRect closeArea = toScreen(
            {layout.scaled(757), layout.scaled(565), layout.windowSize.x, layout.windowSize.y});
        const auto& button = contains(closeArea, mouse) && images.closeButtonHover
                                 ? images.closeButtonHover
                                 : images.closeButton;
        if (button) {
            drawImage(button.get(), {closeArea.left, closeArea.top}, closeArea);
        }

        addHitArea(closeArea, [this]() { closeRequested = true; });
    }

    void openSection(Section section)
    {
        current = section;
        picker = Picker::None;
        auto& opened = state();
        if (!opened.loaded) {
            opened.entries = getReferenceEntries(section);
            opened.loaded = true;
            updateVisible();
        }

        if (opened.selected == game::emptyId && !opened.visible.empty()) {
            opened.selected = opened.entries[opened.visible.front()].id;
        }

        updateCard();
    }

    void updateVisible()
    {
        // Areas of the previous frame refer to rows that may not exist anymore
        hitAreas.clear();

        auto& section = state();
        const auto search = referenceTextToLower(section.search);

        section.visible.clear();
        for (std::size_t i = 0; i < section.entries.size(); ++i) {
            const auto& entry = section.entries[i];
            if ((section.groupUsed && entry.group != section.group)
                || (section.level >= 0 && entry.level != section.level)
                || (!search.empty() && entry.searchText.find(search) == std::string::npos)) {
                continue;
            }

            section.visible.push_back(i);
        }

        const auto order = section.order;
        std::stable_sort(section.visible.begin(), section.visible.end(),
                         [&section, order](std::size_t a, std::size_t b) {
                             const auto& first = section.entries[a];
                             const auto& second = section.entries[b];
                             if (order == SectionState::Order::Id) {
                                 return first.idText < second.idText;
                             }

                             if (order == SectionState::Order::Level
                                 && first.level != second.level) {
                                 return first.level < second.level;
                             }

                             // Objects without names are the last
                             if (first.name.empty() != second.name.empty()) {
                                 return second.name.empty();
                             }

                             return first.searchText < second.searchText;
                         });
        section.scroll.reset();
    }

    void setSearch(const std::string& value)
    {
        static constexpr std::size_t maxLength{40};

        state().search = value.substr(0, maxLength);
        picker = Picker::None;
        updateVisible();
    }

    void select(const game::CMidgardID& id)
    {
        if (state().selected != id) {
            state().selected = id;
            updateCard();
        }
    }

    void moveSelection(int step)
    {
        auto& section = state();
        const int count = static_cast<int>(section.visible.size());
        if (picker != Picker::None || !count) {
            return;
        }

        const auto it = std::find_if(section.visible.begin(), section.visible.end(),
                                     [&section](std::size_t index) {
                                         return section.entries[index].id == section.selected;
                                     });
        int row = 0;
        if (it != section.visible.end()) {
            row = std::clamp(static_cast<int>(it - section.visible.begin()) + step, 0, count - 1);
        }

        select(section.entries[section.visible[row]].id);
        section.scroll.showRange(row * layout.rowHeight, (row + 1) * layout.rowHeight);
    }

    void openObject(Section section, const game::CMidgardID& id)
    {
        openSection(section);
        state().selected = id;
        updateCard();

        auto& opened = state();
        for (std::size_t row = 0; row < opened.visible.size(); ++row) {
            if (opened.entries[opened.visible[row]].id == id) {
                const int top = static_cast<int>(row) * layout.rowHeight;
                const int view = layout.listArea.bottom - layout.listArea.top;
                opened.scroll.setSizes(static_cast<int>(opened.visible.size()) * layout.rowHeight,
                                       view);
                opened.scroll.showRange(top, top + layout.rowHeight);
                break;
            }
        }
    }

    void openLink(const game::CMidgardID& id)
    {
        const auto section = getReferenceSection(id);
        if (section == Section::Count) {
            return;
        }

        history.push_back({current, state().selected});
        openObject(section, id);
    }

    void goBack()
    {
        if (history.empty()) {
            return;
        }

        const auto previous = history.back();
        history.pop_back();
        openObject(previous.section, previous.id);
    }

    /** Creates pictures, places them in rows and returns total height. */
    int createPictures(CardLineView& view, const ReferenceLine& line, int width)
    {
        static constexpr int minPictureWidth{86};
        static constexpr int maxTextWidth{136};
        static constexpr int gap{6};

        int left = 0;
        int top = 0;
        int rowSize = 0;
        for (const auto& info : line.pictures) {
            PictureView picture{};
            picture.image.reset(createReferenceImage(getReferenceSection(info.id), info.id));

            CMqPoint size{};
            if (picture.image) {
                picture.image->vftable->getSize(picture.image.get(), &size);
            }

            const std::string font{layout.font + "\\hC;\\vT;"};
            const bool hasIcons = std::any_of(info.caption.begin(), info.caption.end(),
                                              isResourceIcon);
            const int textWidth = hasIcons ? (width - gap) / 2 - 6
                                           : (std::max)(getTextWidth(font + info.caption),
                                                        getTextWidth(font + info.name));
            picture.size = {std::clamp(textWidth + 6, (std::max)(size.x, minPictureWidth),
                                       (std::max)(size.x, maxTextWidth)),
                            size.y};
            picture.captionHeight = picture.caption.create(
                dimColor + info.caption, {picture.size.x, maxTextHeight}, true,
                images.resourceIcons,
                IconText::getCompactLevel(info.caption, picture.size.x, images.resourceIcons));
            picture.nameHeight = getTextHeight(font + info.name, picture.size.x) + 2;
            picture.name.create({picture.size.x, picture.nameHeight});

            if (left > 0 && left + picture.size.x > width) {
                left = 0;
                top += rowSize + gap;
                rowSize = 0;
            }

            picture.position = {left, top};
            left += picture.size.x + gap;
            rowSize = (std::max)(rowSize,
                                 picture.captionHeight + picture.size.y + picture.nameHeight);
            view.pictures.push_back(std::move(picture));
        }

        return top + rowSize;
    }

    static constexpr int treeGap{14};
    static constexpr int treeBorder{2};

    /** Cuts words that are wider than the specified width. */
    static std::string shortenWords(const std::string& text, const std::string& font, int maxWidth)
    {
        std::string result;
        std::size_t start = 0;
        while (start < text.size()) {
            const auto end = (std::min)(text.find(' ', start), text.size());
            auto word = text.substr(start, end - start);
            if (getTextWidth(font + word) > maxWidth) {
                while (word.size() > 1 && getTextWidth(font + word + '.') > maxWidth) {
                    word.pop_back();
                }

                word += '.';
            }

            result += (result.empty() ? "" : " ") + word;
            start = end + 1;
        }

        return result;
    }

    using TreeChildren = std::vector<std::vector<std::size_t>>;

    /**
     * Places units as close to each other as their widths allow, parents are above the middle of
     * their children. Returns width of the tree.
     */
    static int placeTree(const TreeChildren& children,
                         const std::vector<int>& widths,
                         std::vector<int>& centers)
    {
        /** Borders of the subtree on each level relative to the center of its first unit. */
        using Borders = std::vector<std::pair<int, int>>;

        std::vector<Borders> borders(children.size());
        std::vector<int> offsets(children.size());
        for (std::size_t i = children.size(); i-- > 0;) {
            Borders merged;
            for (const auto child : children[i]) {
                const auto& current = borders[child];
                int offset = 0;
                for (std::size_t level = 0; level < (std::min)(merged.size(), current.size());
                     ++level) {
                    const int shift = merged[level].second - current[level].first;
                    offset = level ? (std::max)(offset, shift) : shift;
                }

                offsets[child] = offset;
                for (std::size_t level = 0; level < current.size(); ++level) {
                    const std::pair<int, int> shifted{current[level].first + offset,
                                                      current[level].second + offset};
                    if (level < merged.size()) {
                        merged[level].first = (std::min)(merged[level].first, shifted.first);
                        merged[level].second = (std::max)(merged[level].second, shifted.second);
                    } else {
                        merged.push_back(shifted);
                    }
                }
            }

            const int middle = children[i].empty() ? 0 : offsets[children[i].back()] / 2;
            for (const auto child : children[i]) {
                offsets[child] -= middle;
            }

            const int half = (widths[i] + 1) / 2;
            borders[i].push_back({-half, half});
            for (const auto& level : merged) {
                borders[i].push_back({level.first - middle, level.second - middle});
            }
        }

        int left = 0;
        int right = 0;
        for (const auto& level : borders[0]) {
            left = (std::min)(left, level.first);
            right = (std::max)(right, level.second);
        }

        centers.assign(children.size(), 0);
        centers[0] = -left;
        // Previous units are always before the next ones
        for (std::size_t i = 0; i < children.size(); ++i) {
            for (const auto child : children[i]) {
                centers[child] = centers[i] + offsets[child];
            }
        }

        return right - left;
    }

    /** Creates units of the tree, returns its height. Tree fits the specified size if possible. */
    static int createTree(CardLineView& view, const ReferenceLine& line, const CMqPoint& size)
    {
        /** Space between names. */
        static constexpr int nameGap{4};
        static constexpr int maxDistance{130};
        static constexpr int minWordWidth{30};
        static constexpr double minScale{0.35};

        const auto& nodes = line.tree;
        std::vector<int> depths(nodes.size());
        TreeChildren children(nodes.size());
        int levels = 1;
        // Previous units are always before the next ones
        for (std::size_t i = 1; i < nodes.size(); ++i) {
            children[nodes[i].parent].push_back(i);
            depths[i] = depths[nodes[i].parent] + 1;
            levels = (std::max)(levels, depths[i] + 1);
        }

        std::vector<ImagePtr> images(nodes.size());
        std::vector<CMqPoint> imageSizes(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            images[i].reset(createReferenceImage(Section::Units, nodes[i].id));
            if (images[i]) {
                images[i]->vftable->getSize(images[i].get(), &imageSizes[i]);
            }
        }

        view.tree.resize(nodes.size());
        std::vector<int> wordWidths(nodes.size());
        std::vector<int> widths(nodes.size());
        std::vector<int> centers;
        const auto place = [&](int maxWordWidth) {
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                view.tree[i].text = shortenWords(nodes[i].name, view.treeFont, maxWordWidth);
                wordWidths[i] = getLongestWordWidth(view.tree[i].text, view.treeFont);
                const int imageWidth = static_cast<int>(imageSizes[i].x * minScale)
                                       + 2 * treeBorder;
                widths[i] = (std::max)(wordWidths[i], imageWidth) + nameGap;
            }

            return placeTree(children, widths, centers);
        };

        view.treeFont = layout.font;
        int treeWidth = place(size.x);
        if (treeWidth > size.x) {
            view.treeFont = "\\fSmall;";
            treeWidth = place(size.x);
        }

        // Full name is shown in the footer when the unit is under the cursor
        int maxWordWidth = *std::max_element(wordWidths.begin(), wordWidths.end());
        while (treeWidth > size.x && maxWordWidth > minWordWidth) {
            maxWordWidth -= 2;
            treeWidth = place(maxWordWidth);
        }

        // Neighbors on the same level, units of each level go from left to right
        std::vector<int> previous(nodes.size(), -1);
        std::vector<int> last(levels, -1);
        std::vector<std::size_t> order(nodes.size());
        std::iota(order.begin(), order.end(), std::size_t{});
        std::stable_sort(order.begin(), order.end(), [&centers](std::size_t a, std::size_t b) {
            return centers[a] < centers[b];
        });
        int distance = maxDistance;
        for (const auto i : order) {
            previous[i] = last[depths[i]];
            last[depths[i]] = static_cast<int>(i);
            if (previous[i] >= 0) {
                distance = (std::min)(distance, centers[i] - centers[previous[i]]);
            }
        }

        // Free space of the page is shared between units
        const double stretch = std::clamp(static_cast<double>(maxDistance)
                                              / (std::max)(distance, 1),
                                          1.0,
                                          (std::max)(1.0, static_cast<double>(size.x)
                                                              / (std::max)(treeWidth, 1)));
        const int left = (std::max)(0, (size.x - static_cast<int>(treeWidth * stretch)) / 2);
        for (auto& center : centers) {
            center = left + static_cast<int>(center * stretch);
        }
        distance = static_cast<int>(distance * stretch);

        // Names use free space on both sides, but do not reach their neighbors
        std::vector<int> nameWidths(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            nameWidths[i] = 2 * (std::min)(centers[i], size.x - centers[i]);
        }
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (previous[i] < 0) {
                continue;
            }

            const auto other = static_cast<std::size_t>(previous[i]);
            const int space = centers[i] - centers[other] - nameGap
                              - (wordWidths[i] + wordWidths[other]) / 2;
            nameWidths[i] = (std::min)(nameWidths[i], wordWidths[i] + space);
            nameWidths[other] = (std::min)(nameWidths[other], wordWidths[other] + space);
        }

        /** Words do not fit areas of exactly the same size. */
        static constexpr int nameMargin{4};
        std::vector<int> nameHeights(levels);
        std::vector<int> imageHeights(levels);
        int namesHeight = 0;
        int imagesHeight = 0;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto text = view.treeFont + "\\hC;\\vB;" + view.tree[i].text;
            const int nameWidth = std::clamp(nameWidths[i], wordWidths[i],
                                             (std::max)(getTextWidth(text), wordWidths[i]))
                                  + 2 * nameMargin;
            const int nameLeft = centers[i] - nameWidth / 2;
            const int nameHeight = getTextHeight(text, nameWidth) + 2;
            view.tree[i].nameArea = {nameLeft, 0, nameLeft + nameWidth, nameHeight};
            nameHeights[depths[i]] = (std::max)(nameHeights[depths[i]], nameHeight);
            imageHeights[depths[i]] = (std::max)(imageHeights[depths[i]], imageSizes[i].y);
        }

        for (int i = 0; i < levels; ++i) {
            namesHeight += nameHeights[i];
            imagesHeight += imageHeights[i];
        }

        const int freeHeight = size.y - namesHeight - (levels - 1) * treeGap
                               - levels * 2 * treeBorder;
        const double maxScale = imagesHeight
                                    ? std::clamp(static_cast<double>(freeHeight) / imagesHeight,
                                                 minScale, 1.0)
                                    : 1.0;
        std::fill(imageHeights.begin(), imageHeights.end(), 0);
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            auto& imageSize = imageSizes[i];
            const int maxWidth = (std::max)(distance - nameGap - 2 * treeBorder, 1);
            const double scale = imageSize.x ? (std::min)(maxScale, static_cast<double>(maxWidth)
                                                                        / imageSize.x)
                                             : 1.0;
            imageSize = {static_cast<int>(imageSize.x * scale),
                         static_cast<int>(imageSize.y * scale)};
            imageHeights[depths[i]] = (std::max)(imageHeights[depths[i]], imageSize.y);
        }

        std::vector<int> tops(levels);
        for (int i = 1; i < levels; ++i) {
            tops[i] = tops[i - 1] + nameHeights[i - 1] + imageHeights[i - 1] + 2 * treeBorder
                      + treeGap;
        }

        int height = 0;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            auto& node = view.tree[i];
            const auto& imageSize = imageSizes[i];
            if (images[i]) {
                node.image.reset(createScaledImage(images[i].get(), imageSize, true));
            }

            // Names are on top of portraits even if some of them have a single row
            node.top = tops[depths[i]];
            const int bottom = node.top + nameHeights[depths[i]];
            node.nameArea.top = bottom - (node.nameArea.bottom - node.nameArea.top);
            node.nameArea.bottom = bottom;
            node.name.create({node.nameArea.right - node.nameArea.left,
                              node.nameArea.bottom - node.nameArea.top});

            const int width = imageSize.x + 2 * treeBorder;
            const int imageLeft = centers[i] - width / 2;
            node.imageArea = {imageLeft, bottom, imageLeft + width,
                              bottom + imageSize.y + 2 * treeBorder};
            height = (std::max)(height, node.imageArea.bottom);
        }

        return height;
    }

    /** Chooses the largest font that allows to place cells in two columns. */
    static CellColumns getCellColumns(const ReferenceLine* lines, std::size_t count, int width)
    {
        static constexpr int maxColumns{2};
        static constexpr int columnGap{10};

        CellColumns result;
        for (const auto& font : {layout.font, std::string{"\\fSmall;"}}) {
            result.font = font;
            result.widths.assign(maxColumns, 0);
            for (auto it = lines; it != lines + count; ++it) {
                const auto& line = *it;
                const auto rowsCount = (line.cells.size() + maxColumns - 1) / maxColumns;
                for (std::size_t i = 0; i < line.cells.size(); ++i) {
                    auto& columnWidth = result.widths[i / rowsCount];
                    columnWidth = (std::max)(columnWidth,
                                             getTextWidth(font + line.cells[i].text) + columnGap);
                }
            }

            if (std::accumulate(result.widths.begin(), result.widths.end(), 0) <= width) {
                return result;
            }
        }

        result.font = layout.font;
        result.widths.assign(1, width);
        return result;
    }

    /** Creates images of cells, returns height of the line. */
    static int createCells(CardLineView& view,
                           const ReferenceLine& line,
                           const CellColumns& cardColumns,
                           int width)
    {
        const auto cellColumns = cardColumns.widths.size() > 1 ? cardColumns
                                                               : getCellColumns(&line, 1, width);
        view.cellFont = cellColumns.font;
        const auto columnsCount = cellColumns.widths.size();
        const auto rowsCount = (line.cells.size() + columnsCount - 1) / columnsCount;
        view.cells.resize(line.cells.size());
        for (std::size_t i = 0; i < line.cells.size(); ++i) {
            const auto& info = line.cells[i];
            auto& cell = view.cells[i];
            const auto column = i / rowsCount;
            const int left = std::accumulate(cellColumns.widths.begin(),
                                             cellColumns.widths.begin() + column, 0);
            const int top = static_cast<int>(i % rowsCount) * layout.rowHeight;
            const int cellWidth = cellColumns.widths[column];
            cell.area = {left, top, left + cellWidth, top + layout.rowHeight};
            cell.textWidth = (std::min)(getTextWidth(cellColumns.font + info.text), cellWidth);
            cell.tooltipHeight = (std::min)(getTextHeight(getTooltipText(info),
                                                          getTooltipTextWidth()),
                                            layout.scaled(tooltipMaxHeight));
            cell.image.create({cellWidth, layout.rowHeight});
        }

        return static_cast<int>(rowsCount) * layout.rowHeight;
    }

    static int getLongestWordWidth(const std::string& text, const std::string& font)
    {
        int result = 0;
        std::size_t start = 0;
        while (start < text.size()) {
            const auto end = (std::min)(text.find(' ', start), text.size());
            result = (std::max)(result, getTextWidth(font + text.substr(start, end - start)));
            start = end + 1;
        }

        return result;
    }

    static ImagePtr createIcon(const game::CMidgardID& id)
    {
        static constexpr int iconSize{32};

        const ImagePtr image{createReferenceImage(getReferenceSection(id), id)};
        if (!image) {
            return {};
        }

        CMqPoint size{};
        image->vftable->getSize(image.get(), &size);
        const double scale = static_cast<double>(layout.scaled(iconSize))
                             / (std::max)({size.x, size.y, 1});
        return ImagePtr{
            createScaledImage(image.get(),
                              {static_cast<int>(size.x * scale), static_cast<int>(size.y * scale)},
                              true)};
    }

    void updateCard(bool resetScroll = true)
    {
        static constexpr int emptyLineHeight{8};
        static constexpr int separatorHeight{11};
        static constexpr int maxSideImageWidth{130};

        const auto id = state().selected;
        cardViews.clear();
        cardImage.reset();
        cardImageHeight = 0;
        cardHeight = 0;
        if (resetScroll) {
            cardScroll.reset();
            levelInput = false;
        }

        card = {};
        if (id == game::emptyId) {
            return;
        }

        card = getReferenceCard(current, id, unitLevel, lord);
        // Tree already has a portrait of the first unit
        if (current != Section::Evolution) {
            cardImage.reset(createReferenceImage(current, id));
        }

        for (auto& line : card.lines) {
            line.indent = layout.scaled(line.indent);
        }

        int imageWidth = 0;
        if (cardImage) {
            CMqPoint size{};
            cardImage->vftable->getSize(cardImage.get(), &size);
            cardImageHeight = size.y;
            imageWidth = size.x;
        }

        const bool sideImage = imageWidth > 0 && imageWidth <= maxSideImageWidth;
        const int headerIndent = sideImage ? imageWidth + 8 : 0;

        ReferenceLine nameLine;
        nameLine.copyText = card.name;
        nameLine.text = fmt::format("\\fMedBold;\\c070;020;005;{:s}",
                                    card.name.empty() ? getReferenceText(Text::NoName) : card.name);
        nameLine.indent = headerIndent;

        ReferenceLine idLine;
        idLine.copyText = card.idText;
        idLine.text = fmt::format("{:s}ID: {:s}{:s}", dimColor, textColor, card.idText);
        idLine.indent = headerIndent;
        if (!card.compactHeader) {
            card.lines.insert(card.lines.begin(), idLine);
        }
        card.lines.insert(card.lines.begin(), nameLine);

        // Lines up to the first empty one are on the right side of the image
        std::size_t headerSize = 0;
        while (headerSize < card.lines.size() && !card.lines[headerSize].text.empty()
               && (card.compactHeader || headerSize < 2)) {
            card.lines[headerSize].indent = headerIndent;
            ++headerSize;
        }

        const int width = layout.cardArea.right - layout.cardArea.left;
        int top = sideImage ? 0 : cardImageHeight;
        cardViews.resize(card.lines.size());

        std::vector<int> valueColumns(card.lines.size());
        for (std::size_t i = 0; i < card.lines.size(); ++i) {
            const int column = card.lines[i].valueColumn;
            valueColumns[i] = layout.scaled(column ? column : defaultValueColumn);
        }

        const auto cellColumns = getCellColumns(card.lines.data(), card.lines.size(), width);

        // Values of emphasized lines are right after their labels, labels need a margin
        int emphasizedColumn = 0;
        for (const auto& line : card.lines) {
            if (line.emphasized) {
                emphasizedColumn = (std::max)(emphasizedColumn,
                                              getTextWidth(layout.font + line.text) + 12);
            }
        }
        for (std::size_t i = 0; i < card.lines.size(); ++i) {
            if (card.lines[i].emphasized) {
                valueColumns[i] = emphasizedColumn;
            }
        }

        // Costs of the same block have the same size
        std::vector<int> compactLevels(card.lines.size());
        for (std::size_t i = 0, blockStart = 0; i < card.lines.size(); ++i) {
            const auto& line = card.lines[i];
            if (line.separator) {
                blockStart = i + 1;
                continue;
            }

            const int valueWidth = width - valueColumns[i] - line.indent;
            const int level = IconText::getCompactLevel(line.value, valueWidth,
                                                        images.resourceIcons, line.emphasized);
            compactLevels[i] = i > blockStart ? compactLevels[i - 1] : 0;
            if (level > compactLevels[i]) {
                std::fill(compactLevels.begin() + blockStart, compactLevels.begin() + i + 1, level);
            }
        }

        const auto valuesBelow = placeValuesBelow(compactLevels, width);

        // Longest costs start right after their labels
        for (std::size_t i = 0; i < card.lines.size(); ++i) {
            if (compactLevels[i] < compactLevelsCount || card.lines[i].emphasized) {
                continue;
            }

            int labelWidth = 0;
            std::size_t end = i;
            for (; end < card.lines.size() && !card.lines[end].separator; ++end) {
                const auto& line = card.lines[end];
                if (!line.value.empty()) {
                    labelWidth = (std::max)(labelWidth, getTextWidth(layout.font + line.text));
                }
            }

            // Labels need a margin, see createTree
            for (; i < end; ++i) {
                valueColumns[i] = (std::min)(valueColumns[i], labelWidth + 8);
            }
        }

        fitLists(valueColumns, compactLevels, width);

        int iconBottom = 0;
        for (std::size_t i = 0; i < card.lines.size(); ++i) {
            auto& line = card.lines[i];
            auto& view = cardViews[i];
            // Header is on the right side of the image, other lines are below it
            if (i == headerSize) {
                top = (std::max)(top, cardImageHeight) + emptyLineHeight;
            }

            // Lines without indent are below the icon even if it is higher than its text
            if (iconBottom > top && !line.indent) {
                top = iconBottom;
            }

            view.top = top;
            view.valueColumn = valuesBelow[i] ? layout.scaled(belowValueIndent) : valueColumns[i];
            view.valueTop = 0;
            view.labelTop = 0;
            if (line.icon != game::emptyId) {
                view.icon = createIcon(line.icon);
                if (view.icon) {
                    CMqPoint iconSize{};
                    view.icon->vftable->getSize(view.icon.get(), &iconSize);
                    iconBottom = top + iconSize.y;
                }
            }

            if (line.separator) {
                view.height = separatorHeight;
                top += view.height;
                continue;
            }

            if (!line.tree.empty()) {
                view.height = createTree(view, line,
                                         {width,
                                          layout.cardArea.bottom - layout.cardArea.top - top});
                top += view.height;
                continue;
            }

            if (!line.cells.empty()) {
                view.height = createCells(view, line, cellColumns, width);
                top += view.height;
                continue;
            }

            if (!line.pictures.empty()) {
                view.height = createPictures(view, line, width);
                top += view.height;
                continue;
            }

            if (line.text.empty()) {
                view.height = 0;
                top += emptyLineHeight;
                continue;
            }

            line.text = layout.font + "\\hL;\\vT;" + line.text;
            const int textWidth = line.value.empty() || valuesBelow[i] ? width - line.indent
                                                                       : view.valueColumn - 4;
            view.height = (std::min)(getTextHeight(line.text, textWidth) + 2, maxTextHeight);
            if (!line.value.empty()) {
                const int valueWidth = width - view.valueColumn - line.indent;
                const int valueHeight = view.value.create(line.value, {valueWidth, maxTextHeight},
                                                          false, images.resourceIcons,
                                                          compactLevels[i], line.emphasized);
                if (valuesBelow[i]) {
                    view.valueTop = view.height;
                    view.height += valueHeight + belowValueMargin;
                } else {
                    view.labelTop = view.value.getTextTop();
                    view.height = (std::max)(view.height + view.labelTop, valueHeight);
                }
            }

            view.image.create({textWidth, view.height});
            top += view.height;
        }

        cardHeight = (std::max)(top, cardImageHeight);
    }

    /** Indent of values that are below their labels. */
    static constexpr int belowValueIndent{8};
    static constexpr int belowValueMargin{2};

    /**
     * Emphasized costs that would be too small next to their labels are placed below them,
     * all costs of the block are placed the same way. Returns true for such lines.
     */
    std::vector<bool> placeValuesBelow(std::vector<int>& compactLevels, int width) const
    {
        const auto& lines = card.lines;
        const int valueWidth = width - layout.scaled(belowValueIndent);

        std::vector<bool> result(lines.size());
        for (std::size_t start = 0; start < lines.size();) {
            std::size_t end = start;
            int level = 0;
            int belowLevel = 0;
            for (; end < lines.size() && !lines[end].separator; ++end) {
                const auto& line = lines[end];
                if (line.emphasized) {
                    level = (std::max)(level, compactLevels[end]);
                    belowLevel = (std::max)(belowLevel,
                                            IconText::getCompactLevel(line.value,
                                                                      valueWidth - line.indent,
                                                                      getWindowImages()
                                                                          .resourceIcons,
                                                                      true));
                }
            }

            if (belowLevel < level) {
                for (std::size_t i = start; i < end; ++i) {
                    if (lines[i].emphasized) {
                        result[i] = true;
                        compactLevels[i] = belowLevel;
                    }
                }
            }

            start = end + 1;
        }

        return result;
    }

    /**
     * Values of the block with long lists start right after their labels,
     * font of the longest lists is smaller.
     */
    void fitLists(std::vector<int>& valueColumns, std::vector<int>& compactLevels, int width) const
    {
        static constexpr int maxRows{2};
        static constexpr int maxWideRows{3};
        /** The lowest level that uses small font, see getCompactFont. */
        static constexpr int smallFontLevel{2};

        const int rowHeight = getTextHeight(layout.font + "A", width);
        const auto isList = [](const ReferenceLine& line) {
            return line.list;
        };
        const auto isSeparator = [](const ReferenceLine& line) {
            return line.separator;
        };
        const auto list = std::find_if(card.lines.begin(), card.lines.end(), isList);
        const auto blockEnd = std::find_if(list, card.lines.end(), isSeparator);
        const auto blockStart = std::find_if(std::make_reverse_iterator(list), card.lines.rend(),
                                             isSeparator)
                                    .base();

        const auto hasLonger = [&](int rows) {
            for (std::size_t i = 0; i < card.lines.size(); ++i) {
                const auto& line = card.lines[i];
                if (line.list
                    && getTextHeight(layout.font + line.value,
                                     width - valueColumns[i] - line.indent)
                           > rows * rowHeight + rowHeight / 2) {
                    return true;
                }
            }

            return false;
        };

        if (!hasLonger(maxRows)) {
            return;
        }

        int labelWidth = 0;
        for (auto it = blockStart; it != blockEnd; ++it) {
            labelWidth = (std::max)(labelWidth, getTextWidth(layout.font + it->text));
        }

        for (auto it = blockStart; it != blockEnd; ++it) {
            auto& column = valueColumns[it - card.lines.begin()];
            column = (std::min)(column, labelWidth + 12);
        }

        if (!hasLonger(maxWideRows)) {
            return;
        }

        for (std::size_t i = 0; i < card.lines.size(); ++i) {
            if (card.lines[i].list) {
                compactLevels[i] = smallFontLevel;
            }
        }
    }

    void copy(const std::string& text)
    {
        if (text.empty()) {
            return;
        }

        const auto wide = referenceTextToWide(text);
        if (!OpenClipboard(nullptr)) {
            spdlog::warn("Could not open clipboard, error {:d}", GetLastError());
            return;
        }

        EmptyClipboard();
        const auto size = (wide.size() + 1) * sizeof(wchar_t);
        if (const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size)) {
            std::memcpy(GlobalLock(memory), wide.c_str(), size);
            GlobalUnlock(memory);
            // Clipboard owns the memory only if the call was successful
            if (SetClipboardData(CF_UNICODETEXT, memory)) {
                status = fmt::format("{:s}: {:s}", getReferenceText(Text::Copied), text);
                statusTime = GetTickCount();
            } else {
                GlobalFree(memory);
            }
        }

        CloseClipboard();
    }

    void copySelected(bool name)
    {
        copy(name ? card.name : card.idText);
    }

    void pasteSearch()
    {
        if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(nullptr)) {
            return;
        }

        std::wstring text;
        if (const HANDLE memory = GetClipboardData(CF_UNICODETEXT)) {
            if (const auto data = static_cast<const wchar_t*>(GlobalLock(memory))) {
                text = data;
                GlobalUnlock(memory);
            }
        }

        CloseClipboard();
        appendSearch(text);
    }

    void handleText(int key, std::uint32_t lParam)
    {
        BYTE keyboard[256]{};
        wchar_t characters[8]{};
        if (!GetKeyboardState(keyboard)) {
            return;
        }

        const auto layout = GetKeyboardLayout(0);
        const auto scanCode = MapVirtualKeyExW(key, MAPVK_VK_TO_VSC, layout);
        // Do not change keyboard state, otherwise accents of some layouts are lost
        static constexpr UINT keepState{1 << 2};
        const int count = ToUnicodeEx(key, scanCode, keyboard, characters,
                                      static_cast<int>(std::size(characters)) - 1, keepState,
                                      layout);
        if (count > 0) {
            appendSearch(std::wstring{characters, static_cast<std::size_t>(count)});
        }
    }

    void appendSearch(std::wstring text)
    {
        // Backslash starts format specifiers in texts of the game
        text.erase(std::remove_if(text.begin(), text.end(),
                                  [](wchar_t ch) { return ch < L' ' || ch == L'\\'; }),
                   text.end());
        if (!text.empty()) {
            setSearch(state().search + referenceTextFromWide(text));
        }
    }

    void handleWheel(int direction)
    {
        if (card.baseLevel > 0 && contains(toScreen(layout.levelArea), mouse)) {
            changeUnitLevel(-direction);
            return;
        }

        const bool overCard = mouse.x >= origin.x + (layout.leftPageRight + layout.rightPageX) / 2;
        auto& scroll = overCard ? cardScroll : activeListScroll();
        scroll.scrollBy(direction * (layout.rowHeight * 7 / 2));
    }

    bool grabScrollBar(ScrollBar& bar, SmoothScroll& scroll)
    {
        static constexpr int margin{4};

        const CMqRect area{bar.area.left - margin, bar.area.top, bar.area.right + margin,
                           bar.area.bottom};
        if (scroll.limit() <= 0 || !contains(area, mouse)) {
            return false;
        }

        const int top = bar.thumbTop(scroll);
        const int size = bar.thumbSize(scroll);
        const bool overThumb = mouse.y >= top && mouse.y < top + size;
        bar.grabOffset = overThumb ? mouse.y - top : size / 2;
        bar.dragged = true;
        if (!overThumb) {
            bar.drag(scroll, mouse.y);
        }

        return true;
    }

    static constexpr DWORD statusDuration{2500};
    static constexpr int tooltipWidth{230};
    static constexpr int tooltipMaxHeight{260};
    static constexpr int tooltipMargin{8};

    // Search, filters and scroll positions are kept while the window is closed
    static inline std::array<SectionState, static_cast<std::size_t>(Section::Count)> states;
    static inline Section current{Section::Units};
    /** Chosen level of units, 0 to show units with their base levels. */
    static inline int unitLevel{};
    /** Chosen lord of the spell book. */
    static inline game::LordId lord{game::LordId::Warrior};

    game::IMqRenderer2* renderer{};
    CMqPoint origin{};
    CMqPoint mouse{-1, -1};
    std::chrono::steady_clock::time_point previousTime;
    std::vector<HitArea> hitAreas;
    bool closeRequested{};

    const WindowImages& images{getWindowImages()};
    FillImage backgroundFill;
    FillImage searchFill;
    FillImage levelFill;
    FillImage lordFill;
    bool levelInput{};
    std::string levelText;
    FillImage underline;
    /** Separators of the card. */
    FillImage lineFill;
    FillImage treeFill;
    std::array<TextImage, static_cast<std::size_t>(Label::Count)> labels;
    /** Images are reused, there are more of them than visible rows. */
    std::vector<TextImage> rows;
    ScrollBar listBar;
    ScrollBar cardBar;

    Picker picker{Picker::None};
    SmoothScroll pickerScroll;

    ReferenceCard card;
    std::vector<CardLineView> cardViews;
    FillImage tooltipFill;
    TextImage tooltip;
    /** Cell under the mouse, set while the card is drawn. */
    const ReferenceCell* tooltipCell{};
    int tooltipHeight{};
    ImagePtr cardImage;
    int cardImageHeight{};
    int cardHeight{};
    static inline SmoothScroll cardScroll;
    static inline std::vector<HistoryEntry> history;

    /** Text for the object under the mouse. */
    std::string hint;
    std::string status;
    DWORD statusTime{};
};

/**
 * Raw pointer is used intentionally: images must not be destroyed
 * by static destructors when the game has already freed its renderer.
 */
static ReferenceWindow* referenceWindow{};
/** Mouse buttons pressed before the window was opened, the game waits for their release. */
static std::set<std::uint32_t> pressedButtons;
/** Mouse buttons pressed in the window, the game must not get their release. */
static std::set<std::uint32_t> windowButtons;

/** Interfaces that were shown when the window was opened. */
static std::set<const game::CInterface*> knownInterfaces;
/** The game has shown a new interface, the window is not drawn and closes on the next input. */
static bool windowCovered{};

static void closeReferenceWindow()
{
    delete referenceWindow;
    referenceWindow = nullptr;
    knownInterfaces.clear();
    windowCovered = false;
}

/**
 * Returns true if the game has shown a new interface since the window was opened:
 * start of the turn, battle, exit confirmation. The player must see it.
 */
static bool isWindowCovered(const game::CInterfManagerImpl* manager)
{
    const auto& interfaces = manager->data->interfaces;
    if (windowCovered || !interfaces.length) {
        return windowCovered;
    }

    windowCovered = !knownInterfaces.count(*interfaces.begin());

    // Forget closed interfaces, new ones can be created at the same addresses
    std::set<const game::CInterface*> shown;
    for (const auto interf : interfaces) {
        if (knownInterfaces.count(interf)) {
            shown.insert(interf);
        }
    }

    knownInterfaces.swap(shown);

    return windowCovered;
}

static void openReferenceWindow(const CMqPoint* mouse, const game::CInterfManagerImpl* manager)
{
    if (!isReferenceDataReady()) {
        spdlog::warn("Game reference is not available, game data is not loaded");
        return;
    }

    knownInterfaces.clear();
    for (const auto interf : manager->data->interfaces) {
        knownInterfaces.insert(interf);
    }

    const auto screen = getVisibleArea(manager);
    layout.update({screen.right - screen.left, screen.bottom - screen.top});
    referenceWindow = new ReferenceWindow();
    if (mouse) {
        referenceWindow->handleMouseMove(*mouse);
    }
}

static CMqPoint lastMousePosition{-1, -1};

/**
 * Closes the window if the game has shown something new.
 * Creates it again if size of the screen has changed, for example when battle ends.
 */
static void updateReferenceWindow(const game::CInterfManagerImpl* manager)
{
    if (!referenceWindow) {
        return;
    }

    if (isWindowCovered(manager)) {
        closeReferenceWindow();
    } else if (!ReferenceWindow::isLayoutActual(getVisibleArea(manager))) {
        closeReferenceWindow();
        openReferenceWindow(&lastMousePosition, manager);
    }
}

void openGameReference()
{
    using namespace game;

    if (referenceWindow) {
        return;
    }

    InterfManagerImplPtr manager{};
    CInterfManagerImplApi::get().get(&manager);
    openReferenceWindow(&lastMousePosition, manager.data);
    SmartPointerApi::get().createOrFree((SmartPointer*)&manager, nullptr);
}

static bool preloadRequested{};

void requestGameReferencePreload()
{
    preloadRequested = true;
}

/**
 * Creates images before the window is opened for the first time.
 * They can not be created while a frame is drawn, input events are used instead.
 */
static void preloadReferenceImages(const game::CInterfManagerImpl* manager)
{
    static CMqPoint preloadedSize{};

    const auto screen = getVisibleArea(manager);
    const CMqPoint size{screen.right - screen.left, screen.bottom - screen.top};
    if ((size.x == preloadedSize.x && size.y == preloadedSize.y)
        || (!userSettings().hotkeys.gameReference.key && !preloadRequested)
        || !isReferenceDataReady()) {
        return;
    }

    preloadedSize = size;
    prepareReferenceData();
    layout.update(size);
    getWindowImages();
}

/** Letters and digits without modifier keys are typed into the search field. */
static bool isTypedHotkey(const Hotkey& hotkey)
{
    return !hotkey.ctrl && !hotkey.alt
           && ((hotkey.key >= '0' && hotkey.key <= 'Z') || hotkey.key == VK_SPACE);
}

void __fastcall interfManagerOnKeyPressHooked(game::CInterfManagerImpl* thisptr,
                                              int /*%edx*/,
                                              std::uint32_t message,
                                              std::uint32_t key,
                                              std::uint32_t lParam)
{
    updateReferenceWindow(thisptr);

    const auto messageId = message & 0xffff;
    if (isTurnReplayActive()) {
        // Characters and repeated messages can belong to the hotkey that started the replay
        const bool pressed = messageId == WM_KEYDOWN || messageId == WM_SYSKEYDOWN;
        if ((pressed && !(lParam & 0x40000000)) || messageId == WM_MOUSEWHEEL) {
            stopTurnReplay();
        }

        return;
    }

    const int keyCode = static_cast<int>(key & 0xffff);
    const auto& hotkey = userSettings().hotkeys.gameReference;
    const bool hotkeyPressed = hotkey.key && messageId != WM_MOUSEWHEEL
                               && isHotkeyPressed(hotkey, keyCode);

    // The key is held down
    const bool repeated = (lParam & 0x40000000) != 0;
    if (hotkeyPressed && repeated && (!referenceWindow || !isTypedHotkey(hotkey))) {
        return;
    }

    if (!referenceWindow) {
        if (hotkeyPressed) {
            openReferenceWindow(&lastMousePosition, thisptr);
            return;
        }

        if (scrollItemsWindow(keyCode)) {
            return;
        }

        const auto& optionsHotkey = userSettings().hotkeys.battleOptions;
        if (optionsHotkey.key && messageId != WM_MOUSEWHEEL && !repeated
            && isHotkeyPressed(optionsHotkey, keyCode) && openBattleOptions(thisptr)) {
            return;
        }

        // The game could enable controls after the previous event
        updateInventoryView(thisptr);
        getOriginalFunctions().interfManagerOnKeyPress(thisptr, message, key, lParam);
        updateInventoryView(thisptr);
        return;
    }

    if (keyCode == VK_F12) {
        // Screenshot
        getOriginalFunctions().interfManagerOnKeyPress(thisptr, message, key, lParam);
        return;
    }

    if ((hotkeyPressed && !isTypedHotkey(hotkey))
        || !referenceWindow->handleKey(messageId, keyCode, lParam)) {
        closeReferenceWindow();
    }
}

void __fastcall interfManagerOnMousePressHooked(game::CInterfManagerImpl* thisptr,
                                                int /*%edx*/,
                                                std::uint32_t mouseButton,
                                                std::uint32_t a3,
                                                const game::CMqPoint* point)
{
    updateReferenceWindow(thisptr);

    auto button = mouseButton & 0xffff;
    if (referenceWindow
        && (button == WM_LBUTTONDBLCLK || button == WM_RBUTTONDBLCLK
            || button == WM_MBUTTONDBLCLK)) {
        // The second one of two fast clicks, the window does not need double clicks
        button -= WM_LBUTTONDBLCLK - WM_LBUTTONDOWN;
    }

    const bool pressed = button == WM_LBUTTONDOWN || button == WM_RBUTTONDOWN
                         || button == WM_MBUTTONDOWN;
    // Button up message is always the next one after button down
    const auto pressedButton = pressed ? button : button - 1;

    if (pressed && isTurnReplayActive()) {
        stopTurnReplay();
        windowButtons.insert(pressedButton);
        return;
    }

    if (referenceWindow) {
        if (!referenceWindow->handleMouse(button, *point)) {
            closeReferenceWindow();
        }

        if (pressed) {
            windowButtons.insert(pressedButton);
            return;
        }

        if (!pressedButtons.count(pressedButton)) {
            windowButtons.erase(pressedButton);
            return;
        }
    } else if (!pressed && windowButtons.erase(pressedButton)) {
        return;
    }

    if (pressed) {
        windowButtons.erase(pressedButton);
        pressedButtons.insert(pressedButton);
    } else {
        pressedButtons.erase(pressedButton);
    }

    updateInventoryView(thisptr);
    getOriginalFunctions().interfManagerOnMousePress(thisptr, mouseButton, a3, point);
    inventoryViewOnMousePress(thisptr, button);
    updateInventoryView(thisptr);
}

const game::CMqPoint& getLastMousePosition()
{
    return lastMousePosition;
}

void __fastcall interfManagerOnMouseMoveHooked(game::CInterfManagerImpl* thisptr,
                                               int /*%edx*/,
                                               std::uint32_t a2,
                                               const game::CMqPoint* point)
{
    lastMousePosition = *point;
    updateReferenceWindow(thisptr);
    if (referenceWindow) {
        referenceWindow->handleMouseMove(*point);
        return;
    }

    preloadReferenceImages(thisptr);
    prepareTileInfo(thisptr);
    getOriginalFunctions().interfManagerOnMouseMove(thisptr, a2, point);
    updateInventoryView(thisptr);
}

void __fastcall interfManagerDrawHooked(game::CMqPresentationManager::IPresentation* thisptr,
                                        int /*%edx*/,
                                        game::IMqRenderer2* renderer)
{
    using namespace game;

    getOriginalFunctions().interfManagerDraw(thisptr, renderer);
    const auto manager = static_cast<CInterfManagerImpl*>(thisptr);
    if (!referenceWindow || isWindowCovered(manager)) {
        drawTurnReplay(manager, renderer);
        drawTileInfo(manager, renderer);
        return;
    }

    referenceWindow->draw(renderer, getVisibleArea(manager));

    // The game has already drawn the cursor, but it is below the window
    CMqPresentationManager::IPresentation* cursor = manager->data->cursorImpl.data;
    if (cursor) {
        cursor->vftable->draw(cursor, renderer);
    }
}

} // namespace hooks
