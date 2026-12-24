/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RACIALSNONCOMBATSTRATEGY_H
#define PLAYERBOTS_RACIALSNONCOMBATSTRATEGY_H

#include "NonCombatStrategy.h"

class PlayerbotAI;

class RacialsNonCombatStrategy : public NonCombatStrategy
{
public:
    RacialsNonCombatStrategy(PlayerbotAI* botAI) : NonCombatStrategy(botAI) {}

    std::string const getName() override { return "racials noncombat"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
};

class RacialsPvpStrategy : public NonCombatStrategy
{
public:
    RacialsPvpStrategy(PlayerbotAI* botAI) : NonCombatStrategy(botAI) {}

    std::string const getName() override { return "racials pvp"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
};

#endif
