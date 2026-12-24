/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RACIALHELPER_H
#define PLAYERBOTS_RACIALHELPER_H

#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "SharedDefines.h"
#include "SpellMgr.h"
#include <array>

namespace ai
{
// Sourced from wow-mod-forever-racials; must match the ids in its src/ForeverRacials.cpp.
// CombatStrategy.cpp wires all five; RacialsNonCombatStrategy.cpp wires Perception for PvP.
static constexpr uint32 SPELL_PERCEPTION = 20600;
static constexpr uint32 SPELL_BIG_GAME_HUNTER = 90100;
static constexpr uint32 SPELL_ELUNES_LIGHT = 90101;
static constexpr uint32 SPELL_EUREKA = 90103;
static constexpr uint32 SPELL_EXPANSIVE_MIND_POWER = 90104;
static constexpr uint32 SPELL_SHATTER_CURSE = 90105;
static constexpr uint32 SPELL_TOUCH_OF_THE_GRAVE = 90106;
static constexpr uint32 SPELL_PLAINSRUNNING = 90108;
static constexpr uint32 SPELL_CULTIVATION = 90110;
static constexpr uint32 SPELL_RAPID_REGENERATION = 90111;

// The module's own spells (901xx) only exist when its spell_dbc SQL is installed. Perception (20600)
// is stock DBC, so the module teaches it behind another of its spells; use that as its marker.
inline void LearnForeverRacialSpells(Player* bot)
{
    if (!bot)
        return;

    bool moduleInstalled = true;
    bool enabled = false;
    std::array<uint32, 2> spellIds = {};

    switch (bot->getRace())
    {
        case RACE_HUMAN:
            spellIds[0] = SPELL_PERCEPTION;
            enabled = sPlayerbotAIConfig.ForeverRacialHumanEnabled;
            moduleInstalled = sSpellMgr->GetSpellInfo(SPELL_ELUNES_LIGHT) != nullptr;
            break;
        case RACE_DWARF:
            spellIds[0] = SPELL_BIG_GAME_HUNTER;
            enabled = sPlayerbotAIConfig.ForeverRacialDwarfEnabled;
            break;
        case RACE_NIGHTELF:
            spellIds[0] = SPELL_ELUNES_LIGHT;
            enabled = sPlayerbotAIConfig.ForeverRacialNightElfEnabled;
            break;
        case RACE_GNOME:
            spellIds[0] = SPELL_EUREKA;
            enabled = sPlayerbotAIConfig.ForeverRacialGnomeEnabled;
            break;
        case RACE_ORC:
            spellIds[0] = SPELL_SHATTER_CURSE;
            enabled = sPlayerbotAIConfig.ForeverRacialOrcEnabled;
            break;
        case RACE_UNDEAD_PLAYER:
            spellIds[0] = SPELL_TOUCH_OF_THE_GRAVE;
            enabled = sPlayerbotAIConfig.ForeverRacialUndeadEnabled;
            break;
        case RACE_TAUREN:
            // The module's one Tauren switch gates both spells.
            spellIds[0] = SPELL_PLAINSRUNNING;
            spellIds[1] = SPELL_CULTIVATION;
            enabled = sPlayerbotAIConfig.ForeverRacialTaurenEnabled;
            break;
        case RACE_TROLL:
            spellIds[0] = SPELL_RAPID_REGENERATION;
            enabled = sPlayerbotAIConfig.ForeverRacialTrollEnabled;
            break;
        default:
            return;
    }

    if (!enabled || !moduleInstalled)
        return;

    for (uint32 spellId : spellIds)
    {
        if (!spellId || bot->HasSpell(spellId) || !sSpellMgr->GetSpellInfo(spellId))
            continue;

        bot->learnSpell(spellId, false);
    }

    // Expansive Mind's hidden half is a passive aura, not a spell to learn (learning it would print
    // "You have learned a new spell"), and passive auras aren't saved. A full randomize cancels it
    // (CancelAuras), so restore it like the hunter's hidden Lone Wolf aura.
    if (bot->getRace() == RACE_GNOME && !bot->HasAura(SPELL_EXPANSIVE_MIND_POWER) &&
        sSpellMgr->GetSpellInfo(SPELL_EXPANSIVE_MIND_POWER))
        bot->AddAura(SPELL_EXPANSIVE_MIND_POWER, bot);
}
}

#endif
