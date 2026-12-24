/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RacialsNonCombatStrategy.h"
#include "Playerbots.h"
#include "RacialHelper.h"

namespace
{
constexpr uint32 SPELL_CANNIBALIZE = 20577;
}

void RacialsNonCombatStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Do not chain NonCombatStrategy::InitTriggers: the "nc" strategy already adds its nodes.
    Player* bot = botAI->GetBot();

    if (bot->HasSpell(SPELL_CANNIBALIZE))
        triggers.push_back(new TriggerNode("cannibalize", {NextAction("cannibalize", 4.25f)}));
}

void RacialsPvpStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Do not chain NonCombatStrategy::InitTriggers: the "nc" strategy already adds its nodes.
    if (sPlayerbotAIConfig.ForeverRacialHumanEnabled && botAI->GetBot()->HasSpell(ai::SPELL_PERCEPTION))
        triggers.push_back(new TriggerNode("stealth nearby", {NextAction("perception", ACTION_NORMAL + 5)}));
}
