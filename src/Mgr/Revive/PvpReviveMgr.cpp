/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PvpReviveMgr.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

#include "AiObjectContext.h"
#include "Corpse.h"
#include "GameGraveyard.h"
#include "Group.h"
#include "Map.h"
#include "MapMgr.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotOperation.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "RandomPlayerbotMgr.h"
#include "SharedDefines.h"
#include "TravelMgr.h"

namespace
{
constexpr uint32 PVP_CORPSE_FAIR_MAX_DEATH_COUNT = 3;
constexpr uint32 CORPSE_ESCAPE_DEATH_COUNT = 5;
constexpr float FAIR_FIGHT_ENEMY_RADIUS = 200.0f;
constexpr float FAIR_FIGHT_FRIENDLY_RADIUS = 150.0f;
constexpr float GRAVE_CAMP_SCAN_RADIUS = 200.0f;
constexpr uint32 ENEMY_LEVEL_MARGIN = 5;

constexpr uint8 VERDICT_NONE = 0;
constexpr uint8 VERDICT_CORPSE = 1;
constexpr uint8 VERDICT_GRAVEYARD = 2;
constexpr uint8 VERDICT_ZONE = 3;
constexpr uint8 VERDICT_ZONE_FAILED = 4;

constexpr uint8 ESCAPE_RESULT_NONE = 0;
constexpr uint8 ESCAPE_RESULT_WAITING = 1;
constexpr uint8 ESCAPE_RESULT_SUCCESS = 2;
constexpr uint8 ESCAPE_RESULT_FAILED = 3;

float Distance2dSq(float x1, float y1, float x2, float y2)
{
    float const dx = x1 - x2;
    float const dy = y1 - y2;
    return dx * dx + dy * dy;
}

std::vector<Player*> GetAliveEnemyPlayers(Player* bot, Map* map, WorldObject const* phaseRef)
{
    std::vector<Player*> enemies;
    if (!bot || !map)
        return enemies;

    for (auto const& ref : map->GetPlayers())
    {
        Player* player = ref.GetSource();
        if (!player || player == bot || !player->IsAlive())
            continue;
        if (phaseRef && !player->InSamePhase(phaseRef))
            continue;
        if (player->IsGameMaster() && !player->isGMVisible())
            continue;
        if (player->GetTeamId() == TEAM_NEUTRAL || player->GetTeamId() == bot->GetTeamId())
            continue;
        enemies.push_back(player);
    }
    return enemies;
}

bool IsFightDisadvantaged(Player* bot, Corpse* corpse)
{
    if (!bot || !corpse)
        return false;

    Map* corpseMap = corpse->GetMap();
    if (!corpseMap)
        return false;

    uint32 const corpseMapId = corpse->GetMapId();
    float const corpseX = corpse->GetPositionX();
    float const corpseY = corpse->GetPositionY();
    float const friendlyRadiusSq = FAIR_FIGHT_FRIENDLY_RADIUS * FAIR_FIGHT_FRIENDLY_RADIUS;
    float const enemyRadiusSq = FAIR_FIGHT_ENEMY_RADIUS * FAIR_FIGHT_ENEMY_RADIUS;

    uint32 friendlyCount = 1;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || member->GetMapId() != corpseMapId)
                continue;
            if (Distance2dSq(member->GetPositionX(), member->GetPositionY(), corpseX, corpseY) <= friendlyRadiusSq)
                ++friendlyCount;
        }
    }

    uint32 enemyCount = 0;
    uint32 maxEnemyLevel = 0;
    for (Player* enemy : GetAliveEnemyPlayers(bot, corpseMap, corpse))
    {
        if (Distance2dSq(enemy->GetPositionX(), enemy->GetPositionY(), corpseX, corpseY) > enemyRadiusSq)
            continue;
        ++enemyCount;
        if (enemyCount > friendlyCount)
            return true;
        maxEnemyLevel = std::max(maxEnemyLevel, static_cast<uint32>(enemy->GetLevel()));
    }

    return enemyCount > friendlyCount || (enemyCount > 0 && maxEnemyLevel > bot->GetLevel() + ENEMY_LEVEL_MARGIN);
}

GraveyardStruct const* PickUncampedGrave(Player* bot)
{
    struct GraveCandidate
    {
        GraveyardStruct const* grave;
        float distanceSq;
    };

    std::vector<GraveCandidate> candidates;
    for (auto const& pair : sGraveyard->GetGraveyardData())
    {
        GraveyardStruct const& grave = pair.second;
        if (grave.Map != bot->GetMapId())
            continue;

        uint32 const zoneId = sMapMgr->GetZoneId(PHASEMASK_NORMAL, grave.Map, grave.x, grave.y, grave.z);
        GraveyardData const* data = sGraveyard->FindGraveyardData(grave.ID, zoneId);
        if (!data || !data->IsNeutralOrFriendlyToTeam(bot->GetTeamId()))
            continue;

        candidates.push_back({&grave, Distance2dSq(bot->GetPositionX(), bot->GetPositionY(), grave.x, grave.y)});
    }

    if (candidates.empty())
        return nullptr;

    std::sort(candidates.begin(), candidates.end(),
              [](GraveCandidate const& lhs, GraveCandidate const& rhs) { return lhs.distanceSq < rhs.distanceSq; });

    std::vector<Player*> enemies = GetAliveEnemyPlayers(bot, bot->GetMap(), bot);

    GraveyardStruct const* bestCamped = nullptr;
    float bestNearestEnemyDist = -1.0f;
    for (auto const& candidate : candidates)
    {
        float nearestSq = std::numeric_limits<float>::max();
        for (Player* enemy : enemies)
        {
            float const enemyDistSq =
                Distance2dSq(enemy->GetPositionX(), enemy->GetPositionY(), candidate.grave->x, candidate.grave->y);
            nearestSq = std::min(nearestSq, enemyDistSq);
        }

        float const nearestEnemyDist = std::sqrt(nearestSq);
        if (nearestEnemyDist > GRAVE_CAMP_SCAN_RADIUS)
            return candidate.grave;

        // All graves are camped: keep the grave with the farthest nearest enemy. Ties keep the closest grave.
        if (nearestEnemyDist > bestNearestEnemyDist)
        {
            bestNearestEnemyDist = nearestEnemyDist;
            bestCamped = candidate.grave;
        }
    }

    return bestCamped;
}
}

// Run the zone escape on the world thread and record the result for the map thread to pick up.
class PvpReviveMgr::PvpReviveEscapeOperation : public PlayerbotOperation
{
public:
    PvpReviveEscapeOperation(ObjectGuid botGuid, uint32 epoch) : _botGuid(botGuid), _epoch(epoch) {}

    bool Execute() override
    {
        ObjectGuid::LowType const botCounter = _botGuid.GetCounter();
        Player* bot = ObjectAccessor::FindPlayer(_botGuid);
        if (!bot || !bot->IsInWorld() || !bot->isDead())
        {
            sPvpReviveMgr.OnEscapeFinished(botCounter, _epoch, false);
            return false;
        }

        if (!sPvpReviveMgr.IsEscapeCurrent(botCounter, _epoch))
            return false;

        bool success = false;
        try
        {
            success = sRandomPlayerbotMgr.TryRevive(bot);
        }
        catch (...)
        {
            success = false;
        }

        sPvpReviveMgr.OnEscapeFinished(botCounter, _epoch, success);
        return success;
    }

    ObjectGuid GetBotGuid() const override { return _botGuid; }

    std::string GetName() const override { return "ReviveEscape"; }

private:
    ObjectGuid _botGuid;
    uint32 _epoch;
};

PvpReviveMgr::State* PvpReviveMgr::FindStateLocked(ObjectGuid::LowType botCounter)
{
    auto it = _states.find(botCounter);
    return it == _states.end() ? nullptr : &it->second;
}

void PvpReviveMgr::EraseStateLocked(std::unordered_map<ObjectGuid::LowType, State>::iterator it)
{
    if (it->second.escapeQueued)
        _pendingEscapes.fetch_sub(1, std::memory_order_release);
    _states.erase(it);
}

void PvpReviveMgr::QueueEscapeLocked(State& state, uint32 epoch)
{
    if (state.escapeQueued)
        return;

    state.escapeQueued = true;
    state.escapeEpoch = epoch;
    state.escapeResult = ESCAPE_RESULT_WAITING;
    _pendingEscapes.fetch_add(1, std::memory_order_release);
}

void PvpReviveMgr::ClearEscapeLocked(State& state)
{
    if (state.escapeQueued)
        _pendingEscapes.fetch_sub(1, std::memory_order_release);

    state.escapeQueued = false;
    state.escapeEpoch = 0;
    state.escapeResult = ESCAPE_RESULT_NONE;
}

// BG deaths do not increment the death count, but every revive action returns early in a battleground,
// so the next non-BG death changes the count and invalidates any stale verdict or escape before use.
void PvpReviveMgr::InvalidateIfDeathChangedLocked(State& state, uint32 deathCount)
{
    if (state.decisionComputing && state.decisionDeathCount != deathCount)
    {
        state.decisionComputing = false;
        state.decisionDeathCount = 0;
    }

    if (state.decisionValid && state.decisionDeathCount != deathCount)
    {
        state.decisionValid = false;
        state.decisionDeathCount = 0;
        state.verdict = VERDICT_NONE;
        state.graveId = 0;
    }

    if (state.escapeQueued && state.escapeEpoch != deathCount)
        ClearEscapeLocked(state);
}

bool PvpReviveMgr::IsEscapeCurrent(ObjectGuid::LowType botCounter, uint32 epoch)
{
    std::lock_guard<std::mutex> lock(_mutex);
    State const* state = FindStateLocked(botCounter);
    return state && state->escapeQueued && state->escapeEpoch == epoch &&
           state->escapeResult == ESCAPE_RESULT_WAITING;
}

void PvpReviveMgr::EnsureDecision(PlayerbotAI* botAI, Player* bot, Corpse* corpse, uint32 deathCount)
{
    if (!botAI || !bot || !corpse || botAI->HasGameClientMaster())
        return;
    if (corpse->GetType() != CORPSE_RESURRECTABLE_PVP)
        return;

    ObjectGuid::LowType const botCounter = bot->GetGUID().GetCounter();
    {
        std::lock_guard<std::mutex> lock(_mutex);
        State& state = _states[botCounter];
        if (state.decisionValid && state.decisionDeathCount == deathCount)
            return;

        state.decisionComputing = true;
        state.decisionValid = false;
        state.decisionDeathCount = deathCount;
        state.verdict = VERDICT_NONE;
        state.graveId = 0;
    }

    bool const disadvantaged = IsFightDisadvantaged(bot, corpse);
    uint8 verdict = VERDICT_CORPSE;
    if (deathCount >= CORPSE_ESCAPE_DEATH_COUNT)
        verdict = VERDICT_ZONE;
    else if (deathCount > PVP_CORPSE_FAIR_MAX_DEATH_COUNT || disadvantaged)
        verdict = VERDICT_GRAVEYARD;

    uint32 graveId = 0;
    if (verdict == VERDICT_GRAVEYARD)
    {
        GraveyardStruct const* grave = PickUncampedGrave(bot);
        graveId = grave ? grave->ID : 0;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    State* state = FindStateLocked(botCounter);
    if (!state || !state->decisionComputing || state->decisionDeathCount != deathCount)
        return;

    state->verdict = verdict;
    state->graveId = graveId;
    state->decisionValid = true;
    state->decisionComputing = false;
}

PvpReviveDirective PvpReviveMgr::GetDirective(PlayerbotAI* botAI, Player* bot, Corpse* corpse, uint32 deathCount)
{
    if (bot)
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (State* state = FindStateLocked(bot->GetGUID().GetCounter()))
            InvalidateIfDeathChangedLocked(*state, deathCount);
    }

    if (!botAI || !bot || botAI->HasGameClientMaster())
        return PvpReviveDirective::Default;

    EnsureDecision(botAI, bot, corpse, deathCount);

    uint8 verdict = VERDICT_NONE;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (State const* state = FindStateLocked(bot->GetGUID().GetCounter()))
        {
            if (state->decisionValid && state->decisionDeathCount == deathCount)
                verdict = state->verdict;
        }
    }

    if (verdict == VERDICT_ZONE)
        return PvpReviveDirective::ZoneEscape;
    if (verdict == VERDICT_GRAVEYARD || verdict == VERDICT_ZONE_FAILED)
        return PvpReviveDirective::SpiritHealer;
    return PvpReviveDirective::Default;
}

bool PvpReviveMgr::HandleZoneEscape(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return false;

    AiObjectContext* aiContext = botAI->GetAiObjectContext();
    if (!aiContext)
        return false;

    uint32 const epoch = aiContext->GetValue<uint32>("death count")->Get();
    ObjectGuid::LowType const botCounter = bot->GetGUID().GetCounter();
    {
        std::lock_guard<std::mutex> lock(_mutex);
        State& state = _states[botCounter];
        InvalidateIfDeathChangedLocked(state, epoch);

        // A latched failed escape waits for the next death instead of requeueing every tick.
        if (!state.escapeQueued && state.decisionValid && state.decisionDeathCount == epoch &&
            state.verdict == VERDICT_ZONE_FAILED)
            return false;

        if (state.escapeQueued)
        {
            if (state.escapeResult == ESCAPE_RESULT_SUCCESS)
                return true;

            if (state.escapeResult == ESCAPE_RESULT_FAILED)
            {
                uint32 const latchedEpoch = state.escapeEpoch;
                ClearEscapeLocked(state);
                state.verdict = VERDICT_ZONE_FAILED;
                state.decisionValid = true;
                state.decisionDeathCount = latchedEpoch;
                return false;
            }

            return true;
        }

        QueueEscapeLocked(state, epoch);
    }

    if (!PlayerbotWorldThreadProcessor::instance().QueueOperation(
            std::make_unique<PvpReviveEscapeOperation>(bot->GetGUID(), epoch)))
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _states.find(botCounter);
        if (it != _states.end())
        {
            ClearEscapeLocked(it->second);
            if (!it->second.decisionValid)
                EraseStateLocked(it);
        }
    }

    return true;
}

PvpGraveOverride PvpReviveMgr::GetGraveOverride(PlayerbotAI* botAI, Player* bot, bool startZone,
                                                GraveyardStruct const*& grave)
{
    if (!botAI || !bot)
        return PvpGraveOverride::None;

    AiObjectContext* aiContext = botAI->GetAiObjectContext();
    if (!aiContext)
        return PvpGraveOverride::None;

    uint32 const deathCount = aiContext->GetValue<uint32>("death count")->Get();
    ObjectGuid::LowType const botCounter = bot->GetGUID().GetCounter();
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (State* state = FindStateLocked(botCounter))
            InvalidateIfDeathChangedLocked(*state, deathCount);
    }

    if (botAI->HasGameClientMaster())
        return PvpGraveOverride::None;

    Corpse* corpse = bot->GetCorpse();
    if (!corpse)
        return PvpGraveOverride::None;

    EnsureDecision(botAI, bot, corpse, deathCount);

    bool const isPvpCorpse = corpse->GetType() == CORPSE_RESURRECTABLE_PVP;

    uint8 verdict = VERDICT_NONE;
    uint32 graveId = 0;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (State const* state = FindStateLocked(botCounter))
        {
            if (state->decisionValid && state->decisionDeathCount == deathCount)
            {
                verdict = state->verdict;
                graveId = state->graveId;
            }
        }
    }

    if (isPvpCorpse && graveId != 0 && (verdict == VERDICT_GRAVEYARD || verdict == VERDICT_ZONE_FAILED))
    {
        if (GraveyardStruct const* storedGrave = sGraveyard->GetGraveyard(graveId))
        {
            grave = storedGrave;
            return PvpGraveOverride::UseGrave;
        }
    }

    if (!startZone && isPvpCorpse)
    {
        GraveyardStruct const* uncampedGrave = PickUncampedGrave(bot);
        if (!uncampedGrave)
            return PvpGraveOverride::SuppressClosest;

        {
            std::lock_guard<std::mutex> lock(_mutex);
            if (State* state = FindStateLocked(botCounter))
            {
                if (state->decisionValid && state->decisionDeathCount == deathCount)
                    state->graveId = uncampedGrave->ID;
            }
        }

        grave = uncampedGrave;
        return PvpGraveOverride::UseGrave;
    }

    return PvpGraveOverride::None;
}

void PvpReviveMgr::OnBotUpdate(PlayerbotAI* botAI, Player* bot)
{
    if (_pendingEscapes.load(std::memory_order_acquire) == 0 || !botAI || !bot || !bot->IsInWorld())
        return;

    AiObjectContext* aiContext = botAI->GetAiObjectContext();
    if (!aiContext)
        return;

    uint32 const currentDeathCount = aiContext->GetValue<uint32>("death count")->Get();

    bool resetDeathCount = false;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _states.find(bot->GetGUID().GetCounter());
        if (it == _states.end() || !it->second.escapeQueued)
            return;

        State& state = it->second;
        if (currentDeathCount != state.escapeEpoch)
        {
            InvalidateIfDeathChangedLocked(state, currentDeathCount);
            return;
        }

        if (state.escapeResult == ESCAPE_RESULT_FAILED)
        {
            uint32 const latchedEpoch = state.escapeEpoch;
            ClearEscapeLocked(state);
            // Latch the failure even while dead or teleporting so dead actions pick a graveyard.
            state.verdict = VERDICT_ZONE_FAILED;
            state.decisionValid = true;
            state.decisionDeathCount = latchedEpoch;
            return;
        }

        if (state.escapeResult == ESCAPE_RESULT_SUCCESS)
        {
            if (!bot->IsAlive() || bot->IsBeingTeleported())
                return;

            EraseStateLocked(it);
            resetDeathCount = true;
        }
        else
            return;
    }

    if (resetDeathCount)
        aiContext->GetValue<uint32>("death count")->Set(0);
}

void PvpReviveMgr::OnPlayerLogout(Player* bot)
{
    if (!bot)
        return;

    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _states.find(bot->GetGUID().GetCounter());
    if (it != _states.end())
        EraseStateLocked(it);
}

void PvpReviveMgr::OnEscapeFinished(ObjectGuid::LowType botCounter, uint32 epoch, bool success)
{
    std::lock_guard<std::mutex> lock(_mutex);
    State* state = FindStateLocked(botCounter);
    if (!state || !state->escapeQueued || state->escapeEpoch != epoch ||
        state->escapeResult != ESCAPE_RESULT_WAITING)
        return;

    state->escapeResult = success ? ESCAPE_RESULT_SUCCESS : ESCAPE_RESULT_FAILED;
}
