/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ANActions.h"
#include "ANTriggers.h"
#include "Playerbots.h"
#include "ThreatHelpers.h"

#include <cmath>

namespace
{
// Full circle on purpose: the spike can spawn exactly under the bot, where a half-plane search has no
// good direction. Angles are tried straight away first, then to each side.
constexpr float IMPALE_EXIT_ANGLES[] = {0.0f,           float(M_PI_4),       -float(M_PI_4),       float(M_PI_2),
                                        -float(M_PI_2), float(M_PI) * 3 / 4, -float(M_PI) * 3 / 4, float(M_PI)};
}  // namespace

bool AttackWebWrapAction::isUseful() { return !PlayerbotAI::IsHeal(bot); }
bool AttackWebWrapAction::Execute(Event /*event*/)
{
    Unit* webWrap = nullptr;
    GuidVector targets = AI_VALUE(GuidVector, "possible targets no los");

    for (auto i = targets.begin(); i != targets.end(); ++i)
    {
        Unit* unit = botAI->GetUnit(*i);
        if (unit && unit->GetEntry() == NPC_WEB_WRAP)
        {
            webWrap = unit;
            break;
        }
    }
    if (!webWrap || AI_VALUE(Unit*, "current target") == webWrap)
    {
        return false;
    }

    return Attack(webWrap);
}

bool WatchersTargetAction::isUseful() { return !PlayerbotAI::IsHeal(bot); }
bool WatchersTargetAction::Execute(Event /*event*/)
{
    // Always prioritise web wraps
    Unit* currTarget = AI_VALUE(Unit*, "current target");
    if (currTarget && currTarget->GetEntry() == NPC_WEB_WRAP) { return false; }

    // Do not search all units in range!
    // There are many adds we don't want to aggro in close proximity,
    // only check in-combat adds now.
    GuidVector attackers = AI_VALUE(GuidVector, "attackers");
    Unit* priorityTargets[4] = {nullptr, nullptr, nullptr, nullptr};

    for (auto& attacker : attackers)
    {
        Unit* npc = botAI->GetUnit(attacker);
        if (!npc)
        {
            continue;
        }
        switch (npc->GetEntry())
        {
            // Focus skirmishers first
            case NPC_WATCHER_SKIRMISHER:
                priorityTargets[0] = npc;
                break;
            // Then shadowcaster. This doesn't work so well for the shadowcaster
            // + skirmisher pack - ideally we would kill the watcher second.
            // But don't want to make this unnecessarily complex and rigid...
            // Will revisit if this causes problems in heroic.
            case NPC_WATCHER_SHADOWCASTER:
                priorityTargets[1] = npc;
                break;
            // Named watcher next
            case NPC_WATCHER_SILTHIK:
            case NPC_WATCHER_GASHRA:
            case NPC_WATCHER_NARJIL:
                priorityTargets[2] = npc;
                break;
            // Warrior last
            case NPC_WATCHER_WARRIOR:
                priorityTargets[3] = npc;
                break;
        }
    }

    for (Unit* target : priorityTargets)
    {
        // Attack the first valid split target in the priority list
        if (target)
        {
            if (currTarget != target)
            {
                return Attack(target);
            }
            // Don't continue loop here, the target exists so we don't
            // want to move down the prio list. We just don't need to send attack
            // command again, just return false and exit the loop that way
            return false;
        }
    }

    return false;
}

bool AnubarakDodgePoundAction::isUseful() { return !AI_VALUE2(bool, "behind", "current target"); }
bool AnubarakDodgePoundAction::Execute(Event /*event*/)
{
    Unit* boss = FindThreatTarget(bot, "anub'arak");
    if (!boss) { return false; }

    float distance = bot->GetExactDist2d(boss->GetPosition());
    // Extra units to move into the boss, instead of being just 1 pixel past his midpoint.
    // Can be adjusted - this value tends to mirror how a human would play,
    // and visibly ensures you won't get hit while not creating excessive movements.
    float distanceExtra = 2.0f;
    return Move(bot->GetAngle(boss), distance + distanceExtra);
}

bool AnubarakDodgeImpaleAction::Execute(Event /*event*/)
{
    // Re-issuing the same destination every tick is rejected as a duplicate, so throttle new requests.
    if (getMSTime() - moveInterval < uint32(lastMoveTimer))
        return false;

    // Stamp even when no exit is found, so a boxed-in bot does not rerun the search every tick.
    lastMoveTimer = getMSTime();

    Creature* spike = bot->FindNearestCreature(NPC_IMPALE_TARGET, IMPALE_EXIT_DISTANCE);
    if (!spike)
        return false;

    Position const centre = spike->GetPosition();
    float const base = centre.GetExactDist2d(bot) < 0.5f ? 0.0f : centre.GetAngle(bot);
    for (float offset : IMPALE_EXIT_ANGLES)
    {
        float const angle = base + offset;
        float x = centre.GetPositionX() + std::cos(angle) * IMPALE_EXIT_DISTANCE;
        float y = centre.GetPositionY() + std::sin(angle) * IMPALE_EXIT_DISTANCE;
        float z = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;

        // The collision check follows the path mesh, which can run down a steep side. Keep the escape on
        // the same ground: nothing steeper than 45 degrees up or down from the bot.
        if (std::abs(z - bot->GetPositionZ()) > bot->GetExactDist2d(x, y))
            continue;

        // A wall can cut the spot short; accept it only when it is still clear of the blast.
        if (centre.GetExactDist2d(x, y) < IMPALE_HIT_RADIUS + 1.0f)
            continue;

        if (MoveTo(bot->GetMapId(), x, y, z, false, false, true, false, MovementPriority::MOVEMENT_COMBAT))
        {
            // The core holds a point move while a channel blocks movement, so the move above can
            // succeed; only then is the channel worth stopping.
            if (bot->IsMovementPreventedByCasting())
                bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
            return true;
        }
    }
    return false;
}
