/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINHELPER_H
#define PLAYERBOTS_PALADINHELPER_H

#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "SpellMgr.h"
#include "Unit.h"
#include <initializer_list>

namespace ai::paladin
{
static constexpr uint32 SPELL_HAND_OF_PROTECTION = 1022;
static constexpr uint32 SPELL_HAND_OF_SALVATION = 1038;
static constexpr uint32 SPELL_HAND_OF_FREEDOM = 1044;
static constexpr uint32 SPELL_HAND_OF_SACRIFICE = 6940;

// Sourced from mod-forever-paladin; its HolyStrike.Enable / SealOfFury.Enable switches can take them away.
static constexpr uint32 SPELL_HOLY_STRIKE = 13953;
static constexpr uint32 SPELL_SEAL_OF_FURY = 90080;

static constexpr uint32 HOLY_SHIELD_REFRESH_MS = 2000;

inline void LearnForeverPaladinSpells(Player* bot)
{
    if (!bot || bot->getClass() != CLASS_PALADIN)
        return;

    // 90080 only exists when mod-forever-paladin SQL is installed; 13953 is stock DBC so cannot serve as marker.
    if (!sSpellMgr->GetSpellInfo(SPELL_SEAL_OF_FURY))
        return;

    if (sPlayerbotAIConfig.ForeverHolyStrikeEnabled && bot->GetLevel() >= sPlayerbotAIConfig.ForeverHolyStrikeLevel
        && !bot->HasSpell(SPELL_HOLY_STRIKE))
        bot->learnSpell(SPELL_HOLY_STRIKE, false);

    if (sPlayerbotAIConfig.ForeverSealOfFuryEnabled && bot->GetLevel() >= sPlayerbotAIConfig.ForeverSealOfFuryLevel
        && !bot->HasSpell(SPELL_SEAL_OF_FURY))
        bot->learnSpell(SPELL_SEAL_OF_FURY, false);
}

inline bool HasHandFromCaster(Unit* target, Unit* caster, std::initializer_list<uint32> spellIds)
{
    if (!target || !caster)
        return false;

    for (uint32 spellId : spellIds)
    {
        if (target->HasAura(spellId, caster->GetGUID()))
            return true;
    }

    return false;
}

inline bool HasAnyPaladinHandFromCaster(Unit* target, Unit* caster)
{
    return HasHandFromCaster(target, caster,
        { SPELL_HAND_OF_PROTECTION, SPELL_HAND_OF_SALVATION, SPELL_HAND_OF_FREEDOM, SPELL_HAND_OF_SACRIFICE });
}
}

#endif
