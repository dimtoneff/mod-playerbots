/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PVPREVIVEMGR_H
#define PLAYERBOTS_PVPREVIVEMGR_H

#include "Common.h"
#include "ObjectGuid.h"
#include <atomic>
#include <mutex>
#include <unordered_map>

class Corpse;
class Player;
class PlayerbotAI;
struct GraveyardStruct;

enum class PvpReviveDirective : uint8
{
    Default,
    SpiritHealer,
    ZoneEscape,
};

enum class PvpGraveOverride : uint8
{
    None,
    UseGrave,
    SuppressClosest,
};

/// PvP corpse/graveyard camping policy. Decides once per death whether a
/// masterless bot walks back to its corpse, uses an uncamped graveyard, or
/// escapes to another zone on the world thread. Escape state is manager-owned
/// and keyed by bot GUID counter.
class PvpReviveMgr
{
public:
    static PvpReviveMgr& instance()
    {
        static PvpReviveMgr instance;
        return instance;
    }

    void OnBotUpdate(PlayerbotAI* botAI, Player* bot);
    void OnPlayerLogout(Player* bot);
    PvpReviveDirective GetDirective(PlayerbotAI* botAI, Player* bot, Corpse* corpse, uint32 deathCount);
    bool HandleZoneEscape(PlayerbotAI* botAI, Player* bot);
    PvpGraveOverride GetGraveOverride(PlayerbotAI* botAI, Player* bot, bool startZone,
                                      GraveyardStruct const*& grave);
    void OnEscapeFinished(ObjectGuid::LowType botCounter, uint32 epoch, bool success);

private:
    PvpReviveMgr() = default;
    PvpReviveMgr(PvpReviveMgr const&) = delete;
    PvpReviveMgr& operator=(PvpReviveMgr const&) = delete;
    PvpReviveMgr(PvpReviveMgr&&) = delete;
    PvpReviveMgr& operator=(PvpReviveMgr&&) = delete;

    class PvpReviveEscapeOperation;

    struct State
    {
        bool decisionValid = false;
        uint32 decisionDeathCount = 0;
        bool decisionComputing = false;
        uint8 verdict = 0;
        uint32 graveId = 0;
        bool escapeQueued = false;
        uint32 escapeEpoch = 0;
        uint8 escapeResult = 0;
    };

    State* FindStateLocked(ObjectGuid::LowType botCounter);
    void EraseStateLocked(std::unordered_map<ObjectGuid::LowType, State>::iterator it);
    void QueueEscapeLocked(State& state, uint32 epoch);
    void ClearEscapeLocked(State& state);
    void InvalidateIfDeathChangedLocked(State& state, uint32 deathCount);
    void EnsureDecision(PlayerbotAI* botAI, Player* bot, Corpse* corpse, uint32 deathCount);
    bool IsEscapeCurrent(ObjectGuid::LowType botCounter, uint32 epoch);

    std::mutex _mutex;
    std::unordered_map<ObjectGuid::LowType, State> _states;
    std::atomic<uint32> _pendingEscapes{0};
};

#define sPvpReviveMgr PvpReviveMgr::instance()

#endif
