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

#include "spellbookhooks.h"
#include "autodialog.h"
#include "currency.h"
#include "dialoginterf.h"
#include "dynamiccast.h"
#include "formattedtext.h"
#include "gamereferencedata.h"
#include "gameutils.h"
#include "globaldata.h"
#include "image2decorator.h"
#include "image2scaled.h"
#include "lordcat.h"
#include "lordtype.h"
#include "middatacache.h"
#include "midplayer.h"
#include "midspellcast.h"
#include "originalfunctions.h"
#include "phasegame.h"
#include "spellbookinterf.h"
#include "strategicspell.h"
#include "textboxinterf.h"
#include "utils.h"
#include "widgetinterf.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <fmt/format.h>
#include <string>
#include <vector>

namespace hooks {

namespace {

struct Mana
{
    ResourceIcon icon;
    std::int16_t game::Bank::* amount;
};

/** In the order of available mana at the bottom of the page. */
constexpr std::array<Mana, 5> manas{{
    {ResourceIcon::DeathMana, &game::Bank::deathMana},
    {ResourceIcon::RunicMana, &game::Bank::runicMana},
    {ResourceIcon::LifeMana, &game::Bank::lifeMana},
    {ResourceIcon::InfernalMana, &game::Bank::infernalMana},
    {ResourceIcon::GroveMana, &game::Bank::groveMana},
}};

using ManaImages = std::array<const game::IMqImage2*, manas.size()>;

struct CostRow
{
    /** Text without line breaks. */
    std::string caption;
    game::Bank cost;
};

struct PlacedIcon
{
    const game::IMqImage2* image;
    game::CMqPoint position;
};

constexpr game::CMqPoint iconSize{20, 17};
constexpr int iconGap{3};
constexpr int leftIndent{8};
constexpr int maxColumnWidth{58};

} // namespace

static const ManaImages& getManaImages()
{
    // Never freed: the renderer is destroyed before static objects
    static const ManaImages images = [] {
        ManaImages result{};
        for (std::size_t i = 0; i < manas.size(); ++i) {
            const ImagePtr source{
                game::AutoDialogApi::get().loadImage(getResourceImageName(manas[i].icon))};
            if (source) {
                result[i] = createScaledImages(source.get(), {iconSize})[0];
            }
        }

        return result;
    }();

    return images;
}

static int getTextHeight(const game::CTextBoxInterf* textBox, const std::string& text, int width)
{
    using namespace game;

    const char* format = textBox->data->format.string;
    const std::string formatted{(format ? format : "") + text};

    FormattedTextPtr formattedText{};
    IFormattedTextApi::get().getFormattedText(&formattedText);
    const int height = formattedText.data->vftable->getTextHeight(formattedText.data,
                                                                  formatted.c_str(), width);
    SmartPointerApi::get().createOrFree((SmartPointer*)&formattedText, nullptr);
    return height;
}

static std::string getCaption(const char* textId)
{
    auto text = getInterfaceText(textId);
    static const std::string lineBreak{"\\n"};
    for (auto pos = text.find(lineBreak); pos != std::string::npos; pos = text.find(lineBreak)) {
        text.erase(pos, lineBreak.length());
    }

    return text;
}

static void showCosts(game::CDialogInterf* dialog, const std::vector<CostRow>& rows)
{
    using namespace game;

    const auto textBox = CDialogInterfApi::get().findTextBox(dialog, "TXT_COST");
    if (!textBox) {
        return;
    }

    // Each mana has the same column in all rows
    const auto& images = getManaImages();
    std::vector<std::size_t> columns;
    for (std::size_t i = 0; i < manas.size(); ++i) {
        const auto amount = manas[i].amount;
        if (std::none_of(rows.begin(), rows.end(),
                         [amount](const CostRow& row) { return row.cost.*amount > 0; })) {
            continue;
        }

        if (!images[i]) {
            // Keep names of mana shown by the game
            return;
        }

        columns.push_back(i);
    }

    if (columns.empty()) {
        return;
    }

    const auto area = textBox->vftable->getArea(textBox);
    const int width = area->right - area->left;
    const int columnWidth = (std::min)(maxColumnWidth,
                                       (width - leftIndent) / static_cast<int>(columns.size()));
    const int rowHeight = getTextHeight(textBox, "0\\n0", width)
                          - getTextHeight(textBox, "0", width);

    std::string text;
    std::vector<PlacedIcon> icons;
    int top = 0;
    for (const auto& row : rows) {
        if (!text.empty()) {
            text += "\\n\\n";
            top += rowHeight * 2;
        }

        text += row.caption + "\\n";
        // Long captions of translations can take several rows
        top += rowHeight;
        if (rowHeight > 0) {
            top += (getTextHeight(textBox, row.caption, width) - 1) / rowHeight * rowHeight;
        }

        for (std::size_t i = 0; i < columns.size(); ++i) {
            const int amount = row.cost.*manas[columns[i]].amount;
            if (amount <= 0) {
                continue;
            }

            const int left = leftIndent + static_cast<int>(i) * columnWidth;
            text += fmt::format("\\s{:d};\\t{:d}", left + iconSize.x + iconGap, amount);
            icons.push_back({images[columns[i]], {left, top + (rowHeight - iconSize.y) / 2}});
        }
    }

    CTextBoxInterfApi::get().setString(textBox, text.c_str());

    const auto widget = static_cast<CWidgetInterf*>(
        textBox->vftable->getChild(textBox, &textBox->data->widgetChildIndex));
    if (!widget) {
        return;
    }

    // The widget has a single image with the text, a new one is created each time the text is set.
    // The decorator is freed instead of it and frees it
    for (auto& image : widget->data->images) {
        image.image.data = createImageDecorator(
            image.image.data, [icons](const IMqImage2* source, const ImageRenderParams& params) {
                renderImage(source, params);
                if (!params.start) {
                    return;
                }

                for (const auto& icon : icons) {
                    renderImage(icon.image, params.renderer,
                                {params.start->x + icon.position.x,
                                 params.start->y + icon.position.y},
                                params.area);
                }
            });
        break;
    }
}

static void showSpellCosts(const game::CMidgardID* spellId,
                           game::CPhaseGame* phaseGame,
                           game::CDialogInterf* dialog,
                           bool showResearch)
{
    using namespace game;

    if (!spellId) {
        return;
    }

    const auto& globalApi = GlobalDataApi::get();
    const auto spell = static_cast<const TStrategicSpell*>(
        globalApi.findById((*globalApi.getGlobalData())->spells, spellId));
    if (!spell) {
        return;
    }

    const Bank& castingCost = spell->data->castingCost;
    std::vector<CostRow> rows{{getCaption("X005TA0207"), castingCost}};

    if (showResearch) {
        const auto& phaseApi = CPhaseApi::get();
        const auto phase = &phaseGame->phase;
        Bank researchCost{};
        if (SpellBookInterfApi::get().getResearchCost(&researchCost, phaseApi.getDataCache(phase),
                                                      phaseApi.getCurrentPlayerId(phase),
                                                      spellId)) {
            rows.insert(rows.begin(), {getCaption("X005TA0286"), researchCost});

            Bank total{researchCost};
            BankApi::get().add(&total, &castingCost);
            rows.push_back({fmt::format("\\hL;\\c000;000;000;{:s}:",
                                        getReferenceText(ReferenceText::CostResearchAndCast)),
                            total});
        }
    }

    showCosts(dialog, rows);
}

void __stdcall showResearchSpellHooked(const game::CMidgardID* spellId,
                                       game::CPhaseGame* phaseGame,
                                       game::CDialogInterf* dialog)
{
    getOriginalFunctions().showResearchSpell(spellId, phaseGame, dialog);

    showSpellCosts(spellId, phaseGame, dialog, true);
}

void __stdcall showCastSpellHooked(void* spellInterf,
                                   const game::CMidgardID* spellId,
                                   game::CPhaseGame* phaseGame,
                                   game::CDialogInterf* dialog)
{
    getOriginalFunctions().showCastSpell(spellInterf, spellId, phaseGame, dialog);

    showSpellCosts(spellId, phaseGame, dialog, false);
}

static bool isTradeWindow(const game::SpellBookInterfApi::CSpellBook* window)
{
    const auto& rttiApi{game::RttiApi::get()};
    const auto type{(*rttiApi.typeIdOperator)(window)};
    return !std::strcmp((*rttiApi.typeInfoRawName)(type), ".?AVCTradeSpellInterf@@");
}

void __fastcall spellBookDrawListItemHooked(game::SpellBookInterfApi::CSpellBook* thisptr,
                                            int /*%edx*/,
                                            game::ImagePointList* contents,
                                            const game::CMqRect* lineArea,
                                            int index,
                                            bool selected)
{
    using namespace game;

    getOriginalFunctions().spellBookDrawListItem(thisptr, contents, lineArea, index, selected);

    const auto phase{getClientPhase()};
    if (index < 0 || !phase || isTradeWindow(thisptr)) {
        return;
    }

    const auto objectMap{CPhaseApi::get().getDataCache(phase)};
    const auto playerId{CPhaseApi::get().getCurrentPlayerId(phase)};
    const auto player{objectMap && playerId ? getPlayer(objectMap, playerId) : nullptr};
    const auto spellId{
        thisptr->vftable->getSpellId(thisptr, thisptr->vftable->getSpellLevel(thisptr), index)};
    const auto& spellCastApi{CMidSpellCastApi::get()};
    const auto spellCast{player && spellId ? spellCastApi.get(objectMap) : nullptr};
    if (!spellCast) {
        return;
    }

    const int casts{spellCastApi.getCastsCount(spellCast, playerId, spellId)};
    if (casts <= 0) {
        return;
    }

    const auto& globalApi{GlobalDataApi::get()};
    const auto lord{static_cast<const TLordType*>(
        globalApi.findById((*globalApi.getGlobalData())->lords, &player->lordId))};
    const bool mage{lord && lord->data->lordCategory.id == LordCategories::get().mage->id};

    // Limits are hardcoded in the game
    const auto text{fmt::format("\\hR;\\vB;\\fMedBold;\\c000;000;000;{:d}/{:d}", casts, mage ? 2 : 1)};
    const CMqRect textArea{0, 0, lineArea->right - lineArea->left - 10,
                           lineArea->bottom - lineArea->top - 6};
    ImagePointListApi::get().addText(contents, lineArea, text.c_str(), &textArea, false, 0);
}

} // namespace hooks
