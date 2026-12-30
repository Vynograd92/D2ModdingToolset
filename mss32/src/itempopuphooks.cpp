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

#include "itempopuphooks.h"
#include "autodialog.h"
#include "dialoginterf.h"
#include "game.h"
#include "gamereference.h"
#include "gamereferencedata.h"
#include "globaldata.h"
#include "image2decorator.h"
#include "image2memory.h"
#include "image2scaled.h"
#include "image2text.h"
#include "interfaceutils.h"
#include "interfmanager.h"
#include "itembase.h"
#include "itemcount.h"
#include "iteminterf.h"
#include "itemtypelist.h"
#include "mempool.h"
#include "originalfunctions.h"
#include "pictureinterf.h"
#include "popupdialoginterf.h"
#include "smartptr.h"
#include "textboxinterf.h"
#include "usersettings.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace hooks {

using game::CMqPoint;
using game::CMqRect;

namespace {

/** Size of the visible part of the grid, the rest of the items is scrolled. */
constexpr int maxColumns{5};
constexpr int maxVisibleRows{5};

/** Slot has frame of the inventory around the icon, its size is reduced on small screens. */
constexpr CMqPoint slotSize{75, 70};

/** The game has no separate image of the slot, it is a part of the merchant window. */
constexpr char slotImageName[]{"DLG_MERCHANT_MERCHANTMAIN_T"};
constexpr CMqRect slotImageArea{573, 231, 664, 316};

/** The window is not stretched more than this in one of directions. */
constexpr double minScaleRatio{0.8};

constexpr int scrollBarWidth{6};
constexpr int minScrollThumbHeight{24};

/**
 * Name of the item under the cursor is shown right below the slots when there are few of them,
 * long names have two lines. Otherwise there is only a place at the bottom of the window.
 */
constexpr int maxRowsWithNameBelow{3};
constexpr int nameHeight{38};

/** Area of the items in the original window without title and the row for the item name. */
constexpr CMqRect gridArea{49, 106, 297, 284};
constexpr CMqRect titleArea{71, 76, 271, 102};
constexpr CMqRect hoveredNameArea{99, 283, 243, 305};

constexpr char nameFont[]{"\\fMedbold;\\hC;\\vC;\\c000;000;000;"};

struct PickedItem
{
    game::CMidgardID id{};
    int count{};
};

struct GridCell
{
    game::CMidgardID itemId{};
    ImagePtr icon;
    ImagePtr count;
    ImagePtr name;
    CMqPoint iconSize{};
    /** Position of the cell relative to the grid. */
    CMqRect area{};
};

/** Relation of the window size to the size of the original one. */
struct WindowScale
{
    double x{1.0};
    double y{1.0};
};

struct ItemsGrid
{
    int getMaxFirstRow() const
    {
        return (std::max)(0, rows - visibleRows);
    }

    void scrollTo(int row)
    {
        firstRow = std::clamp(row, 0, getMaxFirstRow());
    }

    /** Areas of the cells are relative to the first row. */
    std::vector<GridCell> cells;
    CMqPoint size{};
    CMqPoint slotSize{};
    ImagePtr slot;
    /** Position of the first cell relative to the grid. */
    CMqPoint cellsOffset{};
    int cellHeight{};
    int columns{};
    int rows{};
    int visibleRows{};
    int firstRow{};
    ImagePtr scrollTrack;
    ImagePtr scrollThumb;
    int scrollThumbHeight{};
    bool scrollDragged{};
    bool mousePressed{};
    /** Where the name of the item under the cursor is shown, relative to the grid. */
    CMqPoint hoveredNamePosition{};
};

/** Grid of the window that is shown now, belongs to the image of this window. */
std::weak_ptr<ItemsGrid> activeGrid;

ImagePtr createFilledImage(const CMqPoint& size, const game::Color& color)
{
    auto image{createImage2Memory(size.x, size.y)};
    if (image) {
        std::fill(image->pixels.begin(), image->pixels.end(), color);
        image->dirty = true;
    }

    return ImagePtr{image};
}

ImagePtr createTextImage(const CMqPoint& size, const std::string& text)
{
    using namespace game;

    auto image = static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)));
    CImage2TextApi::get().constructor(image, size.x, size.y);
    CImage2TextApi::get().setText(image, text.c_str());
    return ImagePtr{image};
}

int scaled(int value, double scale)
{
    return static_cast<int>(std::lround(value * scale));
}

/** Converts area of the original window to the area of the enlarged one. */
CMqRect scaled(const CMqRect& area, const WindowScale& scale)
{
    return {scaled(area.left, scale.x), scaled(area.top, scale.y), scaled(area.right, scale.x),
            scaled(area.bottom, scale.y)};
}

CMqPoint getSize(const CMqRect& area)
{
    return {area.right - area.left, area.bottom - area.top};
}

CMqRect moved(const CMqRect& area, const CMqPoint& offset)
{
    return {area.left + offset.x, area.top + offset.y, area.right + offset.x,
            area.bottom + offset.y};
}

/** Returns the same text that is shown in the inventory. */
std::string getCountText(int count)
{
    std::string text{getInterfaceText("X005TA0323")};
    if (!replace(text, "%NUM%", fmt::format("{:d}", count))) {
        text = fmt::format("\\c255;255;255;\\hR;\\vB;\\fSmall;{:d}", count);
    }

    // The game adds these spaces too
    return text + "  ";
}

int getColumnsCount(int itemsCount)
{
    if (itemsCount <= 3) {
        return itemsCount;
    }

    // 2x2, 3x2, 3x3, 4x3, 4x4, 5x4 and 5x5
    int columns{2};
    while (columns < maxColumns && columns * columns < itemsCount) {
        ++columns;
    }

    return columns;
}

int getRowsCount(int itemsCount)
{
    const int columns{getColumnsCount(itemsCount)};
    return (itemsCount + columns - 1) / columns;
}

int getNameHeight(int visibleRows)
{
    return visibleRows <= maxRowsWithNameBelow ? nameHeight : 0;
}

/** Returns scale of the window that is enough for the visible items and fits the screen. */
WindowScale getWindowScale(const CMqPoint& windowSize, const CMqPoint& screenSize, int itemsCount)
{
    const CMqPoint originalGrid{getSize(gridArea)};
    const int visibleRows{(std::min)(getRowsCount(itemsCount), maxVisibleRows)};

    const int scrollWidth{getRowsCount(itemsCount) > visibleRows ? 2 * scrollBarWidth : 0};

    const double x{static_cast<double>(getColumnsCount(itemsCount) * slotSize.x + scrollWidth)
                   / originalGrid.x};
    const double y{static_cast<double>(visibleRows * slotSize.y + getNameHeight(visibleRows))
                   / originalGrid.y};
    const double maxX{(std::max)(1.0, static_cast<double>(screenSize.x) / windowSize.x)};
    const double maxY{(std::max)(1.0, static_cast<double>(screenSize.y) / windowSize.y)};
    return {std::clamp((std::max)(x, y * minScaleRatio), 1.0, maxX),
            std::clamp((std::max)(y, x * minScaleRatio), 1.0, maxY)};
}

/** Returns area of the screen that is available for the window. */
CMqRect getAvailableArea()
{
    using namespace game;

    InterfManagerImplPtr manager{};
    CInterfManagerImplApi::get().get(&manager);
    const CMqRect area{getVisibleArea(manager.data)};
    SmartPointerApi::get().createOrFreeNoDtor(reinterpret_cast<SmartPointer*>(&manager), nullptr);
    return area;
}

std::string getItemName(const game::CMidgardID& itemId)
{
    using namespace game;

    const auto& globalApi{GlobalDataApi::get()};
    const auto globalData{*globalApi.getGlobalData()};
    const auto item{globalApi.findItemById(globalData->itemTypes, &itemId)};
    const char* name{item ? item->vftable->getName(item) : nullptr};
    return name ? name : "";
}

std::shared_ptr<ItemsGrid> createItemsGrid(const std::vector<PickedItem>& items,
                                           const WindowScale& scale)
{
    using namespace game;

    auto grid{std::make_shared<ItemsGrid>()};

    const int itemsCount{static_cast<int>(items.size())};
    const int columns{getColumnsCount(itemsCount)};
    const int rows{getRowsCount(itemsCount)};
    const int visibleRows{(std::min)(rows, maxVisibleRows)};
    const CMqPoint gridSize{getSize(scaled(gridArea, scale))};
    const int cellsWidth{gridSize.x - (rows > visibleRows ? 2 * scrollBarWidth : 0)};
    const int nameSpace{getNameHeight(visibleRows)};
    const CMqPoint maxCellSize{cellsWidth / columns, (gridSize.y - nameSpace) / visibleRows};
    const double slotScale{(std::min)({1.0, static_cast<double>(maxCellSize.x) / slotSize.x,
                                       static_cast<double>(maxCellSize.y) / slotSize.y})};
    grid->slotSize = {scaled(slotSize.x, slotScale), scaled(slotSize.y, slotScale)};
    // Slots are adjacent to each other
    const CMqPoint cellSize{grid->slotSize};
    grid->cellsOffset = {(cellsWidth - columns * cellSize.x) / 2,
                         (gridSize.y - nameSpace - visibleRows * cellSize.y) / 2};

    const ImagePtr slotSource{AutoDialogApi::get().loadImage(slotImageName)};
    grid->slot.reset(createCroppedImage(slotSource.get(), slotImageArea, grid->slotSize));
    if (!grid->slot) {
        spdlog::warn("Items are shown without slots, failed to get them from {:s}", slotImageName);
    }

    grid->size = gridSize;
    grid->cellHeight = cellSize.y;
    grid->columns = columns;
    grid->rows = rows;
    grid->visibleRows = visibleRows;
    if (rows > visibleRows) {
        grid->scrollThumbHeight = (std::max)(minScrollThumbHeight, gridSize.y * visibleRows / rows);
        grid->scrollTrack = createFilledImage({scrollBarWidth, gridSize.y}, {150, 122, 84, 255});
        grid->scrollThumb = createFilledImage({scrollBarWidth, grid->scrollThumbHeight},
                                              {84, 48, 22, 255});
    }

    const CMqPoint maxIconSize{grid->slotSize.x - 6, grid->slotSize.y - 6};
    const CMqPoint countSize{grid->slotSize.x - 4, grid->slotSize.y - 3};
    const CMqPoint nameSize{nameSpace ? CMqPoint{gridSize.x, nameSpace}
                                      : getSize(scaled(hoveredNameArea, scale))};
    const auto scaledGrid{scaled(gridArea, scale)};
    const auto scaledName{scaled(hoveredNameArea, scale)};
    if (nameSpace) {
        grid->hoveredNamePosition = {0, grid->cellsOffset.y + visibleRows * cellSize.y};
    } else {
        grid->hoveredNamePosition = {scaledName.left - scaledGrid.left,
                                     scaledName.top - scaledGrid.top};
    }

    for (int i = 0; i < itemsCount; ++i) {
        const int row{i / columns};
        const int left{i % columns * cellSize.x};
        const int top{row * cellSize.y};

        GridCell cell;
        cell.itemId = items[i].id;
        cell.area = {left, top, left + cellSize.x, top + cellSize.y};

        cell.icon.reset(gameFunctions().getItemIcon(&items[i].id, 1));
        if (cell.icon) {
            if (const auto icon{createFittedImage(cell.icon.get(), maxIconSize, 1.0)}) {
                cell.icon.reset(icon);
            }

            cell.icon->vftable->getSize(cell.icon.get(), &cell.iconSize);
        }

        cell.count = createTextImage(countSize, getCountText(items[i].count));
        cell.name = createTextImage(nameSize, nameFont + getItemName(items[i].id));
        grid->cells.push_back(std::move(cell));
    }

    return grid;
}

/** Handles dragging of the scroll bar and draws it. */
void updateScrollBar(ItemsGrid& grid, const ImageRenderParams& params)
{
    if (!grid.scrollTrack || !grid.scrollThumb) {
        return;
    }

    const auto mousePosition{getLastMousePosition()};
    const CMqPoint bar{params.start->x + grid.size.x - scrollBarWidth, params.start->y};
    const int range{grid.size.y - grid.scrollThumbHeight};

    const bool pressed{(GetKeyState(VK_LBUTTON) & 0x8000) != 0};
    if (pressed && !grid.mousePressed) {
        // The bar is thin, allow to miss it a bit
        grid.scrollDragged = mousePosition.x >= bar.x - scrollBarWidth
                             && mousePosition.x < bar.x + 2 * scrollBarWidth
                             && mousePosition.y >= bar.y && mousePosition.y < bar.y + grid.size.y;
    }
    grid.mousePressed = pressed;
    grid.scrollDragged = grid.scrollDragged && pressed;

    if (grid.scrollDragged && range > 0) {
        const double offset{mousePosition.y - bar.y - grid.scrollThumbHeight / 2.0};
        grid.scrollTo(static_cast<int>(std::lround(grid.getMaxFirstRow() * offset / range)));
    }

    renderImage(grid.scrollTrack.get(), params.renderer, bar, params.area);
    renderImage(grid.scrollThumb.get(), params.renderer,
                {bar.x, bar.y + range * grid.firstRow / grid.getMaxFirstRow()}, params.area);
}

void drawItemsGrid(ItemsGrid& grid,
                   const ImageRenderParams& params,
                   game::CMidgardID& hoveredItemId)
{
    if (!params.start) {
        return;
    }

    updateScrollBar(grid, params);

    const auto mousePosition{getLastMousePosition()};
    const auto cells{*params.start + grid.cellsOffset};
    // Incomplete row has empty slots
    for (int i = 0; i < grid.visibleRows * grid.columns; ++i) {
        renderImage(grid.slot.get(), params.renderer,
                    {cells.x + i % grid.columns * grid.slotSize.x,
                     cells.y + i / grid.columns * grid.slotSize.y},
                    params.area);
    }

    const std::size_t first = grid.firstRow * grid.columns;
    const std::size_t last = (std::min)(grid.cells.size(), first + grid.visibleRows * grid.columns);

    for (std::size_t i = first; i < last; ++i) {
        const auto& cell{grid.cells[i]};
        const auto area{moved(cell.area, {cells.x, cells.y - grid.firstRow * grid.cellHeight})};
        const CMqPoint slot{area.left, area.top};
        renderImage(cell.icon.get(), params.renderer,
                    {slot.x + (grid.slotSize.x - cell.iconSize.x) / 2,
                     slot.y + (grid.slotSize.y - cell.iconSize.y) / 2},
                    params.area);
        renderImage(cell.count.get(), params.renderer, {slot.x + 2, slot.y + 1}, params.area);

        const bool hovered{mousePosition.x >= area.left && mousePosition.x < area.right
                           && mousePosition.y >= area.top && mousePosition.y < area.bottom};
        if (hovered) {
            hoveredItemId = cell.itemId;
            renderImage(cell.name.get(), params.renderer, *params.start + grid.hoveredNamePosition,
                        params.area);
        }
    }
}

/** Returns true if the window tells about several items, they can be of the same type. */
bool hasSeveralItems(const game::CItemCount* itemCount)
{
    using namespace game;

    int total{};
    const auto data{itemCount->data};
    for (auto entry = data->bgn; entry != data->end; ++entry) {
        if (CMidgardIDApi::get().getType(&entry->itemId) != IdType::ItemGlobal) {
            // Spells have their own title
            return false;
        }

        total += entry->count;
    }

    return total > 1;
}

/** Returns all the items or nothing if they should be shown in the original way. */
std::vector<PickedItem> getItemsToShow(const game::CItemCount* itemCount)
{
    using namespace game;

    if (!userSettings().showItemsTogether) {
        return {};
    }

    const auto data{itemCount->data};
    const auto total{data->end - data->bgn};
    if (total < 2) {
        return {};
    }

    std::vector<PickedItem> items;
    for (auto entry = data->bgn; entry != data->end; ++entry) {
        if (CMidgardIDApi::get().getType(&entry->itemId) != IdType::ItemGlobal) {
            // Spells use the same window
            return {};
        }

        items.push_back({entry->itemId, entry->count});
    }

    return items;
}

/** Changes the window created by the game so it shows all the items. Returns false on failure. */
bool showItemsGrid(game::CItemInterf* itemInterf, const std::vector<PickedItem>& items)
{
    using namespace game;

    auto dialog{*itemInterf->dialog};

    const auto& dialogApi{CDialogInterfApi::get()};
    const auto button{dialogApi.findControl(dialog, "BTN_OK")};
    const auto title{dialogApi.findControl(dialog, "TXT_TITLE")};
    auto picture{dialogApi.findPicture(dialog, "IMG_ITEM")};
    auto itemText{dialogApi.findTextBox(dialog, "TXT_ITEM")};

    const CMqRect oldArea{*dialog->vftable->getArea(dialog)};
    const CMqPoint oldSize{getSize(oldArea)};
    const CMqRect screen{getAvailableArea()};
    const auto scale{getWindowScale(oldSize, getSize(screen), static_cast<int>(items.size()))};
    const CMqPoint newSize{scaled(oldSize.x, scale.x), scaled(oldSize.y, scale.y)};
    // Stay in the center of the old window, but inside the screen
    const auto getPosition = [](int oldPosition, int oldLength, int newLength, int screenStart,
                                int screenEnd) {
        return (std::max)(screenStart, (std::min)(oldPosition - (newLength - oldLength) / 2,
                                                  screenEnd - newLength));
    };
    const CMqPoint position{getPosition(oldArea.left, oldSize.x, newSize.x, screen.left,
                                        screen.right),
                            getPosition(oldArea.top, oldSize.y, newSize.y, screen.top,
                                        screen.bottom)};

    // Frame for a single icon is drawn on the original background, use the same one without it
    ImagePtr background{AutoDialogApi::get().loadImage("_PG0100IX")};
    auto newBackground{
        createScaledImage(background ? background.get() : dialog->data->background, newSize, true)};
    if (!newBackground) {
        spdlog::error("Failed to create background for the items window");
        return false;
    }

    // Areas must be read before the parent is moved
    const CMqRect buttonArea{*button->vftable->getArea(button)};
    const CMqRect opaqueArea{dialog->data->area};

    const CMqRect newArea{position.x, position.y, position.x + newSize.x, position.y + newSize.y};
    dialog->vftable->setArea(dialog, &newArea);
    if (dialog->data->background) {
        dialog->data->background->vftable->destructor(dialog->data->background, 1);
    }
    dialog->data->background = newBackground;

    const auto convert = [&](const CMqRect& area) {
        return moved(scaled(moved(area, {-oldArea.left, -oldArea.top}), scale), position);
    };

    // Interface behind this area is not drawn, setArea only moves it
    dialog->data->area = convert(opaqueArea);

    const auto newTitleArea{moved(scaled(titleArea, scale), position)};
    title->vftable->setArea(title, &newTitleArea);

    // Size of the button is the same, only its position is changed
    const auto scaledButton{convert(buttonArea)};
    const auto buttonSize{getSize(buttonArea)};
    const CMqPoint buttonPosition{(scaledButton.left + scaledButton.right - buttonSize.x) / 2,
                                  (scaledButton.top + scaledButton.bottom - buttonSize.y) / 2};
    const CMqRect newButtonArea{buttonPosition.x, buttonPosition.y, buttonPosition.x + buttonSize.x,
                                buttonPosition.y + buttonSize.y};
    button->vftable->setArea(button, &newButtonArea);

    CTextBoxInterfApi::get().setString(itemText, "");

    // Name of the item under the cursor is drawn below the grid
    CMqRect pictureArea{moved(scaled(gridArea, scale), position)};
    pictureArea.bottom = position.y + scaled(hoveredNameArea.bottom, scale.y);
    picture->vftable->setArea(picture, &pictureArea);

    const auto grid{createItemsGrid(items, scale)};
    activeGrid = grid;
    const CMqPoint offset{};
    CPictureInterfApi::get().setImage(
        picture,
        createCallbackImage(getSize(pictureArea),
                            [grid, itemInterf](const IMqImage2*, const ImageRenderParams& params) {
                                drawItemsGrid(*grid, params, itemInterf->itemId);
                            }),
        &offset);

    return true;
}

} // namespace

void __stdcall createItemInterfHooked(void* task,
                                      game::CPhaseGame* phaseGame,
                                      game::CInterface** itemInterf,
                                      game::CItemCount* itemCount)
{
    using namespace game;

    const auto items{getItemsToShow(itemCount)};
    const bool severalItems{userSettings().showItemsTogether && hasSeveralItems(itemCount)};

    // Shows the first item and removes it from the list
    getOriginalFunctions().createItemInterf(task, phaseGame, itemInterf, itemCount);
    if (!*itemInterf) {
        return;
    }

    auto dialog{*static_cast<CPopupDialogInterf*>(*itemInterf)->dialog};
    const std::string title{getReferenceText(ReferenceText::FoundItems)};
    if (severalItems && !title.empty()
        && CDialogInterfApi::get().findControl(dialog, "TXT_TITLE")) {
        // The game uses the same font
        CTextBoxInterfApi::get().setString(CDialogInterfApi::get().findTextBox(dialog, "TXT_TITLE"),
                                           ("\\flarge;" + title).c_str());
    }

    if (items.empty()) {
        return;
    }

    for (const char* name : {"BTN_OK", "TXT_TITLE", "TXT_ITEM", "IMG_ITEM"}) {
        if (!CDialogInterfApi::get().findControl(dialog, name)) {
            spdlog::error("Items are shown one by one, {:s} is missing in DLG_ITEM", name);
            return;
        }
    }

    // Description of the item under the cursor is shown by the right click
    if (!showItemsGrid(static_cast<CItemInterf*>(*itemInterf), items)) {
        // The game shows the remaining items one by one
        return;
    }

    // All of them are already shown
    for (std::size_t i = 1; i < items.size(); ++i) {
        CItemCountApi::get().removeAt(itemCount, 0);
    }
}

bool scrollItemsWindow(int key)
{
    const auto grid{activeGrid.lock()};
    if (!grid || !grid->getMaxFirstRow()) {
        return false;
    }

    switch (key) {
    case VK_UP:
        grid->scrollTo(grid->firstRow - 1);
        return true;
    case VK_DOWN:
        grid->scrollTo(grid->firstRow + 1);
        return true;
    case VK_PRIOR:
        grid->scrollTo(grid->firstRow - grid->visibleRows);
        return true;
    case VK_NEXT:
        grid->scrollTo(grid->firstRow + grid->visibleRows);
        return true;
    default:
        return false;
    }
}

} // namespace hooks
