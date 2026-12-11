/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HUNTERHELPER_H
#define PLAYERBOTS_HUNTERHELPER_H

#include "Player.h"
#include "SpellMgr.h"

namespace ai::hunter
{
// Sourced from mod-forever-hunter; must match SPELL_LONE_WOLF in its src/ForeverHunter.cpp.
// "Pet Scaling - Master Spell 01", renamed Lone Wolf: a hidden aura every hunter carries.
static constexpr uint32 SPELL_LONE_WOLF = 67552;

// The module adds the hidden aura at login, but a full PlayerbotFactory randomize cancels every
// aura (CancelAuras), so a bot can lose it. Its own 1 s tick then teaches or removes Swoop (51919)
// from the module's config and talent rules; don't duplicate those checks here. 67552 is an
// always-present inert stub in the base spell_dbc, so the GetSpellInfo guard is not a module presence
// check: without the module the aura has no effects and does nothing; with it, its tick runs.
inline void RestoreForeverHunterAura(Player* bot)
{
    if (!bot || bot->getClass() != CLASS_HUNTER)
        return;

    if (bot->HasAura(SPELL_LONE_WOLF))
        return;

    if (!sSpellMgr->GetSpellInfo(SPELL_LONE_WOLF))
        return;

    bot->AddAura(SPELL_LONE_WOLF, bot);
}
}

#endif
