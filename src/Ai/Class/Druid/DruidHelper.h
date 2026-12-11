/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DRUIDHELPER_H
#define PLAYERBOTS_DRUIDHELPER_H

#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "SpellMgr.h"

namespace ai::druid
{
// Sourced from mod-forever-druid; must match SPELL_PULVERIZE in DruidTriggers.h. 24042 is the stock
// client's unused "Test Maul", which the module turns into Pulverize.
static constexpr uint32 SPELL_PULVERIZE = 24042;

// The module gives 24042 the global cooldown (category 133, 1500 ms); stock "Test Maul" never had
// one. The spell id is stock DBC, so its presence can't tell whether the module is installed, but
// that cooldown can.
static constexpr uint32 PULVERIZE_COOLDOWN_CATEGORY = 133;
static constexpr uint32 PULVERIZE_COOLDOWN_MS = 1500;

inline void LearnForeverDruidSpells(Player* bot)
{
    if (!bot || bot->getClass() != CLASS_DRUID)
        return;

    if (!sPlayerbotAIConfig.ForeverPulverizeEnabled || bot->GetLevel() < sPlayerbotAIConfig.ForeverPulverizeLevel)
        return;

    if (bot->HasSpell(SPELL_PULVERIZE))
        return;

    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(SPELL_PULVERIZE);
    if (!spellInfo || spellInfo->StartRecoveryCategory != PULVERIZE_COOLDOWN_CATEGORY ||
        spellInfo->StartRecoveryTime != PULVERIZE_COOLDOWN_MS)
        return;

    bot->learnSpell(SPELL_PULVERIZE, false);
}
}

#endif
