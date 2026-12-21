/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ANTRIGGERS_H
#define PLAYERBOTS_ANTRIGGERS_H

#include "DungeonStrategyUtils.h"
#include "Trigger.h"

enum AzjolNerubIDs
{
    // Krik'thir the Gatewatcher
    NPC_KRIKTHIR                    = 28684,
    NPC_WATCHER_SILTHIK             = 28731,
    NPC_WATCHER_GASHRA              = 28730,
    NPC_WATCHER_NARJIL              = 28729,
    NPC_WATCHER_SKIRMISHER          = 28734,
    NPC_WATCHER_SHADOWCASTER        = 28733,
    NPC_WATCHER_WARRIOR             = 28732,
    DEBUFF_WEB_WRAP                 = 52086,
    NPC_WEB_WRAP                    = 28619,

    // Anub'arak
    SPELL_POUND_N                   = 53472,
    SPELL_POUND_H                   = 59433,
    // 53456 -> 53457 -> 53458 summon this; it casts 53454 (59446 heroic) after 4 s
    NPC_IMPALE_TARGET               = 29184,
};

#define SPELL_POUND                 DUNGEON_MODE(bot, SPELL_POUND_N, SPELL_POUND_H)

// Impale hit radius is 4 yd (SpellRadius.dbc id 26) plus margin for combat reach.
constexpr float IMPALE_HIT_RADIUS = 4.0f;
// The trigger fires inside this exact distance and the escape steps past it.
constexpr float IMPALE_TRIGGER_RADIUS = 7.0f;
constexpr float IMPALE_EXIT_DISTANCE = IMPALE_TRIGGER_RADIUS + 1.5f;

class KrikthirWebWrapTrigger : public Trigger
{
public:
    KrikthirWebWrapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "krik'thir web wrap") {}
    bool IsActive() override;
};

class KrikthirWatchersTrigger : public Trigger
{
public:
    KrikthirWatchersTrigger(PlayerbotAI* botAI) : Trigger(botAI, "krik'thir watchers") {}
    bool IsActive() override;
};

class AnubarakPoundTrigger : public Trigger
{
public:
    AnubarakPoundTrigger(PlayerbotAI* botAI) : Trigger(botAI, "anub'arak pound") {}
    bool IsActive() override;
};

class AnubarakImpaleTrigger : public Trigger
{
public:
    AnubarakImpaleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "anub'arak impale") {}
    bool IsActive() override;
};

#endif
