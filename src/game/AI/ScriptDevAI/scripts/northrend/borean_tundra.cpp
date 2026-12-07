/* This file is part of the ScriptDev2 Project. See AUTHORS file for Copyright information
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/* ScriptData
SDName: Borean_Tundra
SD%Complete: 100
SDComment: Quest support: 11570, 11590, 11592, 11608, 11664, 11673, 11728, 11865, 11878, 11881, 11889, 11895, 11897, 11919, 11940.
SDCategory: Borean Tundra
EndScriptData */

/* ContentData
npc_nesingwary_trapper
npc_sinkhole_kill_credit
npc_lurgglbr
npc_nexus_drake_hatchling
npc_scourged_flamespitter
npc_bonker_togglevolt
npc_jenny
npc_mootoo_the_younger
npc_storm_totem
npc_proudhoof
npc_orphaned_mammoth_calf
EndContentData */

#include "AI/ScriptDevAI/include/sc_common.h"
#include "AI/ScriptDevAI/base/escort_ai.h"
#include "Entities/TemporarySpawn.h"
#include "AI/ScriptDevAI/base/follower_ai.h"
#include "AI/ScriptDevAI/base/pet_ai.h"
#include "Spells/SpellAuras.h"

/*######
## npc_nesingwary_trapper
######*/

enum
{
    NPC_NESINGWARY_TRAPPER  = 25835,
    GO_QUALITY_FUR          = 187983,

    SAY_PHRASE_1            = -1000599,
    SAY_PHRASE_2            = -1000600,
    SAY_PHRASE_3            = -1000601,
    SAY_PHRASE_4            = -1000602
};

struct npc_nesingwary_trapperAI : public ScriptedAI
{
    npc_nesingwary_trapperAI(Creature* pCreature) : ScriptedAI(pCreature) { Reset(); }

    uint8 m_uiPhase;
    uint32 m_uiPhaseTimer;
    ObjectGuid m_playerGuid;
    ObjectGuid m_trapGuid;

    void Reset() override
    {
        m_uiPhase = 0;
        m_uiPhaseTimer = 0;
        m_playerGuid.Clear();
        m_trapGuid.Clear();
    }

    void MoveInLineOfSight(Unit* pWho) override
    {
        if (!m_uiPhase && pWho->GetTypeId() == TYPEID_PLAYER && m_creature->IsWithinDistInMap(pWho, 20.0f))
        {
            m_uiPhase = 1;
            m_uiPhaseTimer = 1000;
            m_playerGuid = pWho->GetObjectGuid();

            if (m_creature->IsTemporarySummon())
            {
                // Get the summoner trap
                if (GameObject* pTrap = m_creature->GetMap()->GetGameObject(m_creature->GetSpawnerGuid()))
                    m_trapGuid = pTrap->GetObjectGuid();
            }
        }

        ScriptedAI::MoveInLineOfSight(pWho);
    }

    void MovementInform(uint32 uiType, uint32 uiPointId) override
    {
        if (uiType != POINT_MOTION_TYPE || !uiPointId)
            return;

        if (GameObject* pTrap = m_creature->GetMap()->GetGameObject(m_trapGuid))
        {
            // respawn the Quality Fur
            if (GameObject* pGoFur = GetClosestGameObjectWithEntry(pTrap, GO_QUALITY_FUR, INTERACTION_DISTANCE))
            {
                if (!pGoFur->IsSpawned())
                {
                    pGoFur->SetRespawnTime(10);
                    pGoFur->Refresh();
                }
            }
        }

        m_uiPhaseTimer = 2000;
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (!m_creature->GetVictim() && m_uiPhaseTimer)
        {
            if (m_uiPhaseTimer <= uiDiff)
            {
                switch (m_uiPhase)
                {
                    case 1:
                        if (GameObject* pTrap = m_creature->GetMap()->GetGameObject(m_trapGuid))
                        {
                            float fX, fY, fZ;
                            pTrap->GetContactPoint(m_creature, fX, fY, fZ);

                            m_creature->SetWalk(false);
                            m_creature->GetMotionMaster()->MovePoint(1, fX, fY, fZ);
                        }
                        m_uiPhaseTimer = 0;
                        break;
                    case 2:
                        switch (urand(0, 3))
                        {
                            case 0: DoScriptText(SAY_PHRASE_1, m_creature); break;
                            case 1: DoScriptText(SAY_PHRASE_2, m_creature); break;
                            case 2: DoScriptText(SAY_PHRASE_3, m_creature); break;
                            case 3: DoScriptText(SAY_PHRASE_4, m_creature); break;
                        }
                        m_creature->HandleEmote(EMOTE_ONESHOT_LOOT);
                        m_uiPhaseTimer = 3000;
                        break;
                    case 3:
                        if (GameObject* pTrap = m_creature->GetMap()->GetGameObject(m_trapGuid))
                        {
                            pTrap->Use(m_creature);

                            if (Player* pPlayer = m_creature->GetMap()->GetPlayer(m_playerGuid))
                            {
                                if (pPlayer->IsAlive())
                                    pPlayer->KilledMonsterCredit(m_creature->GetEntry());
                            }
                        }
                        m_uiPhaseTimer = 0;
                        break;
                }
                ++m_uiPhase;
            }
            else
                m_uiPhaseTimer -= uiDiff;
        }
    }
};

UnitAI* GetAI_npc_nesingwary_trapper(Creature* pCreature)
{
    return new npc_nesingwary_trapperAI(pCreature);
}

/*#####
# npc_oil_stained_wolf
#####*/

enum
{
    SPELL_THROW_WOLF_BAIT           = 53326,
    SPELL_PLACE_WOLF_BAIT           = 46072,                // doesn't appear to be used for anything
    SPELL_HAS_EATEN                 = 46073,
    SPELL_SUMMON_DROPPINGS          = 46075,

    FACTION_MONSTER                 = 634,

    POINT_DEST                      = 1
};

struct npc_oil_stained_wolfAI : public ScriptedAI
{
    npc_oil_stained_wolfAI(Creature* pCreature) : ScriptedAI(pCreature) { Reset(); }

    bool m_bCanCrapInPublic;
    uint32 m_uiPooTimer;

    void Reset() override
    {
        m_bCanCrapInPublic = false;
        m_uiPooTimer = 0;
    }

    void MovementInform(uint32 uiType, uint32 uiPointId) override
    {
        if (uiType != POINT_MOTION_TYPE)
            return;

        if (uiPointId == POINT_DEST)
        {
            DoCastSpellIfCan(m_creature, SPELL_HAS_EATEN);
            m_uiPooTimer = 4000;
        }
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (!m_creature->SelectHostileTarget() || !m_creature->GetVictim())
        {
            if (m_uiPooTimer)
            {
                if (m_uiPooTimer <= uiDiff)
                {
                    if (m_bCanCrapInPublic)
                    {
                        DoCastSpellIfCan(m_creature, SPELL_SUMMON_DROPPINGS);
                        m_creature->GetMotionMaster()->Clear();
                        Reset();
                    }
                    else
                    {
                        m_creature->HandleEmote(EMOTE_ONESHOT_BATTLEROAR);
                        m_bCanCrapInPublic = true;
                        m_uiPooTimer = 3000;
                    }
                }
                else
                    m_uiPooTimer -= uiDiff;
            }

            return;
        }

        DoMeleeAttackIfReady();
    }
};

UnitAI* GetAI_npc_oil_stained_wolf(Creature* pCreature)
{
    return new npc_oil_stained_wolfAI(pCreature);
}

// 53326 - Throw Wolf Bait
struct ThrowWolfBait : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetFaction() != FACTION_MONSTER && !target->HasAura(SPELL_HAS_EATEN))
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        static_cast<Creature*>(target)->SetFactionTemporary(FACTION_MONSTER);
        static_cast<Creature*>(target)->SetWalk(false);

        target->GetMotionMaster()->MoveIdle();

        float fX, fY, fZ;
        caster->GetContactPoint(target, fX, fY, fZ, CONTACT_DISTANCE);
        target->GetMotionMaster()->MovePoint(POINT_DEST, fX, fY, fZ);
    }
};

// 46073 - Has Eaten Recently
struct HasEatenRecently : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        if (apply)
        {
            aura->GetTarget()->HandleEmote(EMOTE_ONESHOT_CUSTOMSPELL01);
        }
        else if (aura->GetTarget()->IsCreature())
        {
            Creature* creature = static_cast<Creature*>(aura->GetTarget());
            creature->setFaction(creature->GetCreatureInfo()->Faction);
        }
    }
};

bool EffectAuraDummy_npc_oil_stained_wolf(const Aura* pAura, bool bApply)
{
    if (pAura->GetId() == SPELL_HAS_EATEN)
    {


        return true;
    }

    return false;
}

/*#####
# npc_sinkhole_kill_credit
#####*/

enum
{
    SPELL_SUMMON_EXPLOSIVES_CART_FIRE   = 46799,
    SPELL_SUMMON_SCOURGE_BURROWER       = 46800,
    SPELL_COSMETIC_HUGE_EXPLOSION       = 46225,
    SPELL_CANNON_FIRE                   = 42445,
};

struct npc_sinkhole_kill_creditAI : public ScriptedAI
{
    npc_sinkhole_kill_creditAI(Creature* pCreature) : ScriptedAI(pCreature) { Reset(); }

    ObjectGuid m_cartGuid;
    ObjectGuid m_wormGuid;
    uint32 m_uiCartTimer;
    uint32 m_uiCartPhase;

    void Reset() override
    {
        m_cartGuid.Clear();
        m_wormGuid.Clear();
        m_uiCartTimer = 2000;
        m_uiCartPhase = 0;
    }

    void JustSummoned(Creature* pSummoned) override
    {
        m_wormGuid = pSummoned->GetObjectGuid();
    }

    void JustSummoned(GameObject* pGo) override
    {
        // Go is not really needed, but ok to use as a check point so only one "event" can be processed at a time
        if (m_cartGuid)
            return;

        // Expecting summoned from mangos dummy effect 46797
        m_cartGuid = pGo->GetObjectGuid();
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (m_cartGuid)
        {
            if (m_uiCartTimer <= uiDiff)
            {
                switch (m_uiCartPhase)
                {
                    case 0:
                        DoCastSpellIfCan(m_creature, SPELL_SUMMON_EXPLOSIVES_CART_FIRE);
                        m_uiCartTimer = 4000;
                        break;
                    case 1:
                        // Unclear if these should be in a dummy effect or not.
                        // The order of spells are correct though.
                        DoCastSpellIfCan(m_creature, SPELL_COSMETIC_HUGE_EXPLOSION, CAST_TRIGGERED);
                        DoCastSpellIfCan(m_creature, SPELL_CANNON_FIRE, CAST_TRIGGERED);
                        break;
                    case 2:
                        DoCastSpellIfCan(m_creature, SPELL_SUMMON_SCOURGE_BURROWER);
                        m_uiCartTimer = 2000;
                        break;
                    case 3:
                        if (Creature* pWorm = m_creature->GetMap()->GetCreature(m_wormGuid))
                        {
                            pWorm->SetDeathState(JUST_DIED);
                            pWorm->SetHealth(0);
                        }
                        m_uiCartTimer = 10000;
                        break;
                    case 4:
                        if (Creature* pWorm = m_creature->GetMap()->GetCreature(m_wormGuid))
                            pWorm->RemoveCorpse();

                        Reset();
                        return;
                }

                ++m_uiCartPhase;
            }
            else
                m_uiCartTimer -= uiDiff;
        }
    }
};

UnitAI* GetAI_npc_sinkhole_kill_credit(Creature* pCreature)
{
    return new npc_sinkhole_kill_creditAI(pCreature);
}

/*######
## npc_lurgglbr
######*/

enum
{
    QUEST_ESCAPE_FROM_WINTERFIN_CAVERNS = 11570,
    GO_CAGE                             = 187369,

    SAY_START_1                         = -1000575,
    SAY_START_2                         = -1000576,
    SAY_END_1                           = -1000577,
    SAY_END_2                           = -1000578
};

struct npc_lurgglbrAI : public npc_escortAI
{
    npc_lurgglbrAI(Creature* pCreature) : npc_escortAI(pCreature)
    {
        m_uiSayTimer = 0;
        m_uiSpeech = 0;
        Reset();
    }

    uint32 m_uiSayTimer;
    uint8 m_uiSpeech;

    void Reset() override
    {
        if (!HasEscortState(STATE_ESCORT_ESCORTING))
        {
            m_uiSayTimer = 0;
            m_uiSpeech = 0;
        }
    }

    void JustStartedEscort() override
    {
        if (GameObject* pCage = GetClosestGameObjectWithEntry(m_creature, GO_CAGE, INTERACTION_DISTANCE))
        {
            if (pCage->GetGoState() == GO_STATE_READY)
                pCage->Use(m_creature);
        }
    }

    void WaypointStart(uint32 uiPointId) override
    {
        switch (uiPointId)
        {
            case 2:
                if (Player* pPlayer = GetPlayerForEscort())
                    DoScriptText(SAY_START_2, m_creature, pPlayer);

                // Cage actually closes here, however it's normally determined by GO template and auto close time

                break;
        }
    }

    void WaypointReached(uint32 uiPointId) override
    {
        switch (uiPointId)
        {
            case 1:
                if (Player* pPlayer = GetPlayerForEscort())
                {
                    m_creature->SetFacingToObject(pPlayer);
                    DoScriptText(SAY_START_1, m_creature, pPlayer);
                }
                break;
            case 26:
                if (Player* pPlayer = GetPlayerForEscort())
                {
                    DoScriptText(SAY_END_1, m_creature, pPlayer);
                    m_uiSayTimer = 3000;
                }
                break;
        }
    }

    void UpdateEscortAI(const uint32 uiDiff) override
    {
        if (!m_creature->SelectHostileTarget() || !m_creature->GetVictim())
        {
            if (m_uiSayTimer)
            {
                if (m_uiSayTimer <= uiDiff)
                {
                    Player* pPlayer = GetPlayerForEscort();

                    if (!pPlayer)
                    {
                        m_uiSayTimer = 0;
                        return;
                    }

                    m_creature->SetFacingToObject(pPlayer);

                    switch (m_uiSpeech)
                    {
                        case 0:
                            DoScriptText(SAY_END_2, m_creature, pPlayer);
                            m_uiSayTimer = 3000;
                            break;
                        case 1:
                            pPlayer->RewardPlayerAndGroupAtEventExplored(QUEST_ESCAPE_FROM_WINTERFIN_CAVERNS, m_creature);
                            m_uiSayTimer = 0;
                            break;
                    }

                    ++m_uiSpeech;
                }
                else
                    m_uiSayTimer -= uiDiff;
            }

            return;
        }

        DoMeleeAttackIfReady();
    }
};

bool QuestAccept_npc_lurgglbr(Player* pPlayer, Creature* pCreature, const Quest* pQuest)
{
    if (pQuest->GetQuestId() == QUEST_ESCAPE_FROM_WINTERFIN_CAVERNS)
    {
        if (npc_lurgglbrAI* pEscortAI = dynamic_cast<npc_lurgglbrAI*>(pCreature->AI()))
        {
            pCreature->SetFactionTemporary(FACTION_ESCORT_N_NEUTRAL_PASSIVE, TEMPFACTION_RESTORE_RESPAWN);
            pEscortAI->Start(false, pPlayer, pQuest);
        }
    }
    return true;
}

UnitAI* GetAI_npc_lurgglbr(Creature* pCreature)
{
    return new npc_lurgglbrAI(pCreature);
}

/*######
## npc_nexus_drake_hatchling
######*/

enum
{
    // combat spells
    SPELL_INTANGIBLE_PRESENCE           = 36513,
    SPELL_NETHERBREATH                  = 36631,

    // quest start spells
    SPELL_DRAKE_HARPOON                 = 46607,                    // initial spell
    SPELL_RED_DRAGONBLOOD               = 46620,                    // applied by aura 46607
    SPELL_CAPTURE_TRIGGER               = 46673,                    // notify the drake that it was captured; triggered by aura 46620 expire
    SPELL_SUBDUED                       = 46675,                    // visual spell; triggered by spell 46673
    SPELL_DRAKE_HATCHLING_SUBDUED       = 46691,                    // inform player that drake has been captured; triggered by spell 46673
    SPELL_DRAKE_VOMIT_PERIODIC          = 46678,                    // visual spell; triggered by spell 46673

    // quest completion spells
    SPELL_DRAKE_TURN_IN                 = 46696,                    // notify the drake that quest is finised
    SPELL_STRIP_AURAS                   = 46693,                    // remove all quest auras
    SPELL_DRAKE_COMPLETION_PING         = 46702,
    SPELL_RAELORASZ_FIREBALL            = 46704,
    SPELL_COMPLETE_IMMOLATION           = 46703,

    NPC_RAELORASZ                       = 26117,                    // quest giver / taker
    NPC_NEXUS_DRAKE_HATCHLING           = 26127,
    NPC_COLDARRA_DRAKE_HUNT_INVISMAN    = 26175,                    // quest credit

    QUEST_DRAKE_HUNT                    = 11919,
    QUEST_DRAKE_HUNT_DAILY              = 11940,

    FACTION_FRIENDLY                    = 35,
};

struct npc_nexus_drake_hatchlingAI : public FollowerAI
{
    npc_nexus_drake_hatchlingAI(Creature* pCreature) : FollowerAI(pCreature) { Reset(); }

    uint32 m_uiNetherbreathTimer;
    uint32 m_uiPresenceTimer;
    uint32 m_uiSubduedTimer;

    void Reset() override
    {
        m_uiNetherbreathTimer = urand(2000, 4000);
        m_uiPresenceTimer     = urand(15000, 17000);
        m_uiSubduedTimer      = 0;
    }

    void EnterEvadeMode() override
    {
        // force check for evading when the faction is changed
        if (m_uiSubduedTimer)
            return;

        FollowerAI::EnterEvadeMode();
    }

    void MoveInLineOfSight(Unit* pWho) override
    {
        FollowerAI::MoveInLineOfSight(pWho);

        if (!m_creature->HasAura(SPELL_SUBDUED) || m_creature->GetVictim())
            return;

        if (pWho->GetEntry() == NPC_COLDARRA_DRAKE_HUNT_INVISMAN && m_creature->IsWithinDistInMap(pWho, 20.0f))
        {
            Player* pPlayer = GetLeaderForFollower();
            if (!pPlayer || !pPlayer->HasAura(SPELL_DRAKE_HATCHLING_SUBDUED))
                return;

            pWho->CastSpell(pPlayer, SPELL_STRIP_AURAS, TRIGGERED_OLD_TRIGGERED);

            // give kill credit, mark the follow as completed and start the final event
            pPlayer->KilledMonsterCredit(NPC_COLDARRA_DRAKE_HUNT_INVISMAN);
            pPlayer->CastSpell(m_creature, SPELL_DRAKE_TURN_IN, TRIGGERED_OLD_TRIGGERED);
            SetFollowComplete(true);
        }
    }

    void JustRespawned() override
    {
        // reset stand state if required
        m_creature->SetStandState(UNIT_STAND_STATE_STAND);

        FollowerAI::JustRespawned();
    }

    void ReceiveAIEvent(AIEventType eventType, Unit* /*pSender*/, Unit* pInvoker, uint32 /*uiMiscValue*/) override
    {
        // start following
        if (eventType == AI_EVENT_START_EVENT && pInvoker->GetTypeId() == TYPEID_PLAYER)
        {
            StartFollow((Player*)pInvoker);
            m_uiSubduedTimer = 3 * MINUTE * IN_MILLISECONDS;
        }
        // timeout; quest failed
        else if (eventType == AI_EVENT_CUSTOM_A)
        {
            // check if the quest isn't already completed
            if (!HasFollowState(STATE_FOLLOW_COMPLETE))
            {
                // force reset
                JustRespawned();
                ScriptedAI::EnterEvadeMode();
            }
        }
    }

    void UpdateFollowerAI(const uint32 uiDiff) override
    {
        if (m_uiSubduedTimer)
        {
            if (m_uiSubduedTimer <= uiDiff)
                m_uiSubduedTimer = 0;
            else
                m_uiSubduedTimer -= uiDiff;
        }

        if (!m_creature->SelectHostileTarget() || !m_creature->GetVictim())
            return;

        if (m_uiNetherbreathTimer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature, SPELL_NETHERBREATH) == CAST_OK)
                m_uiNetherbreathTimer = urand(17000, 20000);
        }
        else
            m_uiNetherbreathTimer -= uiDiff;

        if (m_uiPresenceTimer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature, SPELL_INTANGIBLE_PRESENCE) == CAST_OK)
                m_uiPresenceTimer = urand(18000, 20000);
        }
        else
            m_uiPresenceTimer -= uiDiff;

        DoMeleeAttackIfReady();
    }
};

UnitAI* GetAI_npc_nexus_drake_hatchling(Creature* pCreature)
{
    return new npc_nexus_drake_hatchlingAI(pCreature);
}

// 46607 - Drake Harpoon
struct DrakeHarpoonBorean : public SpellScript, public AuraScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_NEXUS_DRAKE_HATCHLING)
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0 || !apply)
            return;

        Unit* target = aura->GetTarget();
        Unit* caster = aura->GetCaster();
        if (!target->IsCreature() || !caster || !caster->IsPlayer())
            return;

        Creature* drake = static_cast<Creature*>(target);
        // check if drake is already doing the quest
        if (drake->HasAura(SPELL_RED_DRAGONBLOOD) || drake->HasAura(SPELL_SUBDUED))
            return;

        caster->CastSpell(drake, SPELL_RED_DRAGONBLOOD, TRIGGERED_OLD_TRIGGERED);
    }
};

// 46620 - Red Dragonblood
struct RedDragonblood : public SpellScript, public AuraScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_NEXUS_DRAKE_HATCHLING)
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        Unit* target = aura->GetTarget();
        Unit* caster = aura->GetCaster();
        if (!target->IsCreature() || !caster || !caster->IsPlayer())
            return;

        Creature* drake = static_cast<Creature*>(target);

        // start attacking on apply and capture on aura expire
        if (apply)
            drake->AI()->AttackStart(caster);
        else
            caster->CastSpell(drake, SPELL_CAPTURE_TRIGGER, TRIGGERED_OLD_TRIGGERED);
    }
};

// 46675 - Subdued
struct SubduedBorean : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        Unit* target = aura->GetTarget();
        if (!target->AI() || apply)
            return;
        // aura expired - evade
        target->AI()->SendAIEvent(AI_EVENT_CUSTOM_A, target, target);
    }
};

// 46673 - Capture Trigger
struct CaptureTriggerNexusDrake : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_NEXUS_DRAKE_HATCHLING)
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        if (caster->GetTypeId() != TYPEID_PLAYER)
            return;

        if (caster->HasAura(SPELL_DRAKE_HATCHLING_SUBDUED) || target->HasAura(SPELL_SUBDUED))
            return;

        Player* player = static_cast<Player*>(caster);
        if (!player)
            return;

        // check the quest
        if (player->GetQuestStatus(QUEST_DRAKE_HUNT) != QUEST_STATUS_INCOMPLETE && player->GetQuestStatus(QUEST_DRAKE_HUNT_DAILY) != QUEST_STATUS_INCOMPLETE)
            return;

        // evade and set friendly and start following
        static_cast<Creature*>(target)->SetFactionTemporary(FACTION_FRIENDLY, TEMPFACTION_RESTORE_REACH_HOME | TEMPFACTION_RESTORE_RESPAWN);
        target->CombatStop(true);
        target->AI()->SendAIEvent(AI_EVENT_START_EVENT, caster, target);

        // cast visual spells
        target->CastSpell(nullptr, SPELL_DRAKE_VOMIT_PERIODIC, TRIGGERED_OLD_TRIGGERED);
        target->CastSpell(nullptr, SPELL_SUBDUED, TRIGGERED_OLD_TRIGGERED);
        target->CastSpell(caster, SPELL_DRAKE_HATCHLING_SUBDUED, TRIGGERED_OLD_TRIGGERED);
    }
};

// 46696 - Drake Turn-in
struct DrakeTurnInNexusDrake : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_NEXUS_DRAKE_HATCHLING)
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        if (Creature* raelorasz = GetClosestCreatureWithEntry(target, NPC_RAELORASZ, 30.0f))
        {
            // Inform Raelorasz and move in front of him
            target->CastSpell(raelorasz, SPELL_DRAKE_COMPLETION_PING, TRIGGERED_OLD_TRIGGERED);

            float fX, fY, fZ;
            raelorasz->GetContactPoint(target, fX, fY, fZ, CONTACT_DISTANCE);
            target->GetMotionMaster()->Clear(true, true);
            target->GetMotionMaster()->MovePoint(0, fX, fY, fZ);
        }
    }
};

/*#####
# npc_scourged_flamespitter
#####*/

enum
{
    SPELL_REINFORCED_NET                = 46361,
    SPELL_NET                           = 47021,

    SPELL_INCINERATE_COSMETIC           = 45863,
    SPELL_INCINERATE                    = 32707,

    NPC_FLAMESPITTER                    = 25582,
};

struct npc_scourged_flamespitterAI : public ScriptedAI
{
    npc_scourged_flamespitterAI(Creature* pCreature) : ScriptedAI(pCreature) { Reset(); }

    uint32 m_uiIncinerateTimer;
    uint32 m_uiNetExpireTimer;

    void Reset() override
    {
        m_uiIncinerateTimer = urand(1000, 2000);
        m_uiNetExpireTimer = 0;

        m_attackDistance = 10.0f;
    }

    void MovementInform(uint32 uiMoveType, uint32 uiPointId) override
    {
        if (uiMoveType != POINT_MOTION_TYPE || !uiPointId)
            return;

        if (DoCastSpellIfCan(m_creature, SPELL_NET) == CAST_OK)
            m_uiNetExpireTimer = 20000;
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (m_uiNetExpireTimer)
        {
            if (m_uiNetExpireTimer <= uiDiff)
            {
                // evade when the net root has expired
                if (!m_creature->GetVictim())
                    EnterEvadeMode();

                m_uiNetExpireTimer = 0;
            }
            else
                m_uiNetExpireTimer -= uiDiff;
        }

        if (!m_creature->SelectHostileTarget() || !m_creature->GetVictim())
        {
            // incinerate visual on OOC timer, unless creature is rooted
            if (!m_uiNetExpireTimer)
            {
                if (m_uiIncinerateTimer < uiDiff)
                {
                    if (DoCastSpellIfCan(m_creature, SPELL_INCINERATE_COSMETIC) == CAST_OK)
                        m_uiIncinerateTimer = urand(3000, 5000);
                }
                else
                    m_uiIncinerateTimer -= uiDiff;
            }

            return;
        }

        if (m_uiIncinerateTimer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature->GetVictim(), SPELL_INCINERATE) == CAST_OK)
                m_uiIncinerateTimer = urand(3000, 5000);
        }
        else
            m_uiIncinerateTimer -= uiDiff;

        DoMeleeAttackIfReady();
    }
};

UnitAI* GetAI_npc_scourged_flamespitter(Creature* pCreature)
{
    return new npc_scourged_flamespitterAI(pCreature);
}

// 46361 - Reinforced Net
struct ReinforcedNetBorean : public SpellScript, public AuraScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_FLAMESPITTER)
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        Unit* caster = aura->GetCaster();
        if (!caster || !caster->IsPlayer() || !aura->GetTarget()->IsCreature())
            return;

        Creature* creature = static_cast<Creature*>(aura->GetTarget());

        // move the flamespitter to the ground level
        creature->GetMotionMaster()->Clear();
        creature->SetWalk(false);

        float fGroundZ = creature->GetMap()->GetHeight(creature->GetPhaseMask(), creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ());
        creature->GetMotionMaster()->MovePoint(1, creature->GetPositionX(), creature->GetPositionY(), fGroundZ);
    }
};

/*#####
## npc_bonker_togglevolt
#####*/

enum
{
    SAY_BONKER_START            = -1001013,
    SAY_BONKER_GO               = -1001014,
    SAY_BONKER_AGGRO            = -1001015,
    SAY_BONKER_LEFT             = -1001016,
    SAY_BONKER_COMPLETE         = -1001017,

    QUEST_ID_GET_ME_OUTA_HERE   = 11673,
};

struct npc_bonker_togglevoltAI : public npc_escortAI
{
    npc_bonker_togglevoltAI(Creature* pCreature) : npc_escortAI(pCreature) { Reset(); }

    void Reset() override { }

    void Aggro(Unit* /*pWho*/) override
    {
        if (urand(0, 1))
            DoScriptText(SAY_BONKER_AGGRO, m_creature);
    }

    void ReceiveAIEvent(AIEventType eventType, Unit* /*pSender*/, Unit* pInvoker, uint32 uiMiscValue) override
    {
        if (eventType == AI_EVENT_START_ESCORT && pInvoker->GetTypeId() == TYPEID_PLAYER)
        {
            m_creature->SetStandState(UNIT_STAND_STATE_STAND);
            Start(false, (Player*)pInvoker, GetQuestTemplateStore(uiMiscValue));
        }
    }

    void WaypointReached(uint32 uiPointId) override
    {
        switch (uiPointId)
        {
            case 1:
                DoScriptText(SAY_BONKER_START, m_creature);
                break;
            case 2:
                DoScriptText(SAY_BONKER_GO, m_creature);
                // WORKAROUND ALERT - temp ignore pathfinding until we pass the pool
                // creature cannont find a proper swimming path in this area, so ignore pathfinding for the moment
                m_creature->addUnitState(UNIT_STAT_IGNORE_PATHFINDING);
                break;
            case 4:
                DoScriptText(SAY_BONKER_LEFT, m_creature);
                // WORKAROUND END - resume pathfinding
                m_creature->clearUnitState(UNIT_STAT_IGNORE_PATHFINDING);
                break;
            case 33:
                if (Player* pPlayer = GetPlayerForEscort())
                {
                    pPlayer->RewardPlayerAndGroupAtEventExplored(QUEST_ID_GET_ME_OUTA_HERE, m_creature);
                    DoScriptText(SAY_BONKER_COMPLETE, m_creature, pPlayer);
                }
                break;
        }
    }
};

UnitAI* GetAI_npc_bonker_togglevolt(Creature* pCreature)
{
    return new npc_bonker_togglevoltAI(pCreature);
}

bool QuestAccept_npc_bonker_togglevolt(Player* pPlayer, Creature* pCreature, const Quest* pQuest)
{
    if (pQuest->GetQuestId() == QUEST_ID_GET_ME_OUTA_HERE)
    {
        pCreature->AI()->SendAIEvent(AI_EVENT_START_ESCORT, pPlayer, pCreature, pQuest->GetQuestId());
        return true;
    }

    return false;
}

/*######
## npc_jenny
######*/

enum
{
    SPELL_CREATES_CARRIED       = 46340,
    // SPELL_DROP_CRATE         = 46342,                // triggered by dummy aura proc
    SPELL_JENNY_CREDIT_TRIGGER  = 46357,
    SPELL_JENNY_CREDIT          = 46358,

    NPC_FEZZIX                  = 25849,

    QUEST_ID_LOADER_UP          = 11881,

    // Note: spell 46338 has to be allowed in the following areas: 4116; 4117; 4119; 4035; 4037; 4043. Requires DBC update for this to work
};

struct npc_jennyAI : public ScriptedPetAI
{
    npc_jennyAI(Creature* pCreature) : ScriptedPetAI(pCreature)
    {
        m_bEventComplete = false;
        SetReactState(REACT_PASSIVE);
        DoCastSpellIfCan(m_creature, SPELL_CREATES_CARRIED);
        Reset();
    }

    bool m_bEventComplete;

    void Reset() override { }

    void ReceiveAIEvent(AIEventType eventType, Unit* /*pSender*/, Unit* /*pInvoker*/, uint32 /*uiMiscValue*/) override
    {
        if (eventType == AI_EVENT_CUSTOM_A && !m_bEventComplete)
        {
            if (Player* pSummoner = m_creature->GetMap()->GetPlayer(m_creature->GetSpawnerGuid()))
                pSummoner->FailQuest(QUEST_ID_LOADER_UP);

            ((Pet*)m_creature)->Unsummon(PET_SAVE_AS_DELETED);
        }
    }

    void MoveInLineOfSight(Unit* pWho) override
    {
        if (m_bEventComplete)
            return;

        if (pWho->GetEntry() == NPC_FEZZIX && m_creature->IsWithinDistInMap(pWho, 10.0f))
        {
            if (DoCastSpellIfCan(m_creature, SPELL_JENNY_CREDIT) == CAST_OK)
            {
                pWho->CastSpell(m_creature, SPELL_JENNY_CREDIT_TRIGGER, TRIGGERED_OLD_TRIGGERED);
                m_bEventComplete = true;

                float fX, fY, fZ;
                pWho->GetContactPoint(m_creature, fX, fY, fZ);
                m_creature->GetMotionMaster()->MovePoint(0, fX, fY, fZ);
                ((Pet*)m_creature)->Unsummon(PET_SAVE_AS_DELETED);
            }
        }
    }
};

UnitAI* GetAI_npc_jenny(Creature* pCreature)
{
    return new npc_jennyAI(pCreature);
}

// 46340 - Crates Carried
struct CratesCarried : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (!apply)
            if (Creature* target = dynamic_cast<Creature*>(aura->GetTarget()))
                target->AI()->SendAIEvent(AI_EVENT_CUSTOM_A, target, target);
    }
};

/*######
## npc_seaforium_depth_charge
######*/

enum
{
    SPELL_SEAFORIUM_DEPTH_EXPLOSION         = 45502,
};

struct npc_seaforium_depth_chargeAI : public Scripted_NoMovementAI
{
    npc_seaforium_depth_chargeAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature) { Reset(); }

    uint32 m_uiExplosionTimer;

    void Reset() override
    {
        m_uiExplosionTimer = 10000;
    }

    void AttackStart(Unit* /*pWho*/) override { }
    void MoveInLineOfSight(Unit* /*pWho*/) override { }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (m_uiExplosionTimer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature, SPELL_SEAFORIUM_DEPTH_EXPLOSION) == CAST_OK)
            {
                m_creature->ForcedDespawn(1000);
                m_uiExplosionTimer = 10000;
            }
        }
        else
            m_uiExplosionTimer -= uiDiff;
    }
};

UnitAI* GetAI_npc_seaforium_depth_charge(Creature* pCreature)
{
    return new npc_seaforium_depth_chargeAI(pCreature);
}

// 45502 - Seaforium Depth Charge Explosion
struct SeaforiumDepthChargeExplosion : public SpellScript
{
    bool OnCheckTarget(const Spell* /*spell*/, Unit* target, SpellEffectIndex eff) const override
    {
        if (eff == EFFECT_INDEX_1) // knockback: alive players only
            return target->IsPlayer() && target->IsAlive();
        return true;
    }
};

/*######
## npc_mootoo_the_younger
######*/

enum
{
    SAY_MOOTOO_Y_START      = -1001226,
    SAY_1_MOOTOO_Y          = -1001227,
    SAY_2_MOOTOO_Y          = -1001228,
    SAY_3_MOOTOO_Y          = -1001229,
    SAY_4_MOOTOO_Y          = -1001230,
    SAY_5_MOOTOO_Y          = -1001231,
    SAY_6_MOOTOO_Y          = -1001232,
    SAY_7_MOOTOO_Y          = -1001233,
    SAY_8_MOOTOO_Y          = -1001234,
    SAY_9_MOOTOO_Y          = -1001237,
    SAY_CREDIT_MOOTOO_Y     = -1001235,
    SAY_1_ELDER_MOOTOO      = -1001236,
    SAY_2_ELDER_MOOTOO      = -1001238,

    NPC_ELDER_MOOTOO        = 25503,

    QUEST_ESCAPING_THE_MIST = 11664
};

struct npc_mootoo_the_youngerAI : public npc_escortAI
{
    npc_mootoo_the_youngerAI(Creature* pCreature) : npc_escortAI(pCreature) { Reset(); }

    void Reset() override
    {
        if (!HasEscortState(STATE_ESCORT_ESCORTING))
            m_creature->SetStandState(UNIT_STAND_STATE_SIT);
    }

    void WaypointReached(uint32 uiPointId) override
    {
        switch (uiPointId)
        {
            case 1:
                m_creature->SetStandState(UNIT_STAND_STATE_STAND);
                if (Player* pPlayer = GetPlayerForEscort())
                    DoScriptText(SAY_MOOTOO_Y_START, m_creature, pPlayer);
                break;
            case 4:
                DoScriptText(SAY_1_MOOTOO_Y, m_creature);
                break;
            case 9:
                if (Player* pPlayer = GetPlayerForEscort())
                    DoScriptText(SAY_2_MOOTOO_Y, m_creature, pPlayer);
                break;
            case 10:
                m_creature->HandleEmote(EMOTE_ONESHOT_POINT);
                break;
            case 12:
                DoScriptText(SAY_3_MOOTOO_Y, m_creature);
                break;
            case 14:
                DoScriptText(SAY_4_MOOTOO_Y, m_creature);
                break;
            case 15:
                DoScriptText(SAY_5_MOOTOO_Y, m_creature);
                break;
            case 16:
                DoScriptText(SAY_6_MOOTOO_Y, m_creature);
                break;
            case 18:
                DoScriptText(SAY_4_MOOTOO_Y, m_creature);
                break;
            case 19:
                DoScriptText(SAY_7_MOOTOO_Y, m_creature);
                break;
            case 20:
                DoScriptText(SAY_8_MOOTOO_Y, m_creature);
                break;
            case 22:
                DoScriptText(SAY_CREDIT_MOOTOO_Y, m_creature);
                SetRun();
                break;
            case 23:
                if (Player* pPlayer = GetPlayerForEscort())
                    pPlayer->RewardPlayerAndGroupAtEventExplored(QUEST_ESCAPING_THE_MIST, m_creature);
                if (Creature* pFather = GetClosestCreatureWithEntry(m_creature, NPC_ELDER_MOOTOO, 30.0f))
                    DoScriptText(SAY_1_ELDER_MOOTOO, pFather);
                break;
            case 24:
                DoScriptText(SAY_9_MOOTOO_Y, m_creature);
                if (Player* pPlayer = GetPlayerForEscort())
                    if (Creature* pFather = GetClosestCreatureWithEntry(m_creature, NPC_ELDER_MOOTOO, 30.0f))
                        DoScriptText(SAY_2_ELDER_MOOTOO, pFather, pPlayer);
                break;
            case 25:
                if (Creature* pFather = GetClosestCreatureWithEntry(m_creature, NPC_ELDER_MOOTOO, 30.0f))
                    pFather->HandleEmote(EMOTE_ONESHOT_BOW);
                SetEscortPaused(true);
                m_creature->ForcedDespawn(10000);
                break;
        }
    }

    void ReceiveAIEvent(AIEventType eventType, Unit* /*pSender*/, Unit* pInvoker, uint32 uiMiscValue) override
    {
        if (eventType == AI_EVENT_START_ESCORT && pInvoker->GetTypeId() == TYPEID_PLAYER)
            Start(false, (Player*)pInvoker, GetQuestTemplateStore(uiMiscValue));
    }
};

bool QuestAccept_npc_mootoo_the_younger(Player* pPlayer, Creature* pCreature, const Quest* pQuest)
{
    if (pQuest->GetQuestId() == QUEST_ESCAPING_THE_MIST)
    {
        pCreature->AI()->SendAIEvent(AI_EVENT_START_ESCORT, pPlayer, pCreature, pQuest->GetQuestId());
        return true;
    }

    return false;
}

UnitAI* GetAI_npc_mootoo_the_youngerAI(Creature* pCreature)
{
    return new npc_mootoo_the_youngerAI(pCreature);
}

/*######
## npc_storm_totem
######*/

enum
{
    QUEST_MASTER_THE_STORM = 11895,
    NPC_STORM_TEMPEST      = 26045,
};

bool NpcSpellClick_npc_storm_totem(Player* pPlayer, Creature* pClickedCreature, uint32 /*uiSpellId*/)
{
    if (pPlayer->GetQuestStatus(QUEST_MASTER_THE_STORM) == QUEST_STATUS_INCOMPLETE && !pPlayer->IsInCombat() && !GetClosestCreatureWithEntry(pPlayer, NPC_STORM_TEMPEST, 30.0f))
        pClickedCreature->SummonCreature(NPC_STORM_TEMPEST, 3403.64f, 4133.09f, 18.04f, 5.65f, TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 10000);

    return true;
}

/*######
## npc_proudhoof
######*/

enum
{
    SAY_QUEST_START         = -1001312,
    SAY_QUEST_INTRO         = -1001313,
    SAY_AMBUSH              = -1001314,
    SAY_AGGRO               = -1001315,
    SAY_AMBUSH_COMPLETE     = -1001316,
    SAY_FINAL_BATTLE        = -1001317,
    SAY_QUEST_END           = -1001318,

    SPELL_FORCEFUL_CLEAVE   = 35473,

    NPC_RISEN_LONGRUNNER    = 25350,
    NPC_GHOSTLY_SAGE        = 25351,
    NPC_COMMANDER_STEELJAW  = 25359,
    NPC_CARAVAN_GUARD       = 25338,

    QUEST_WE_STRIKE         = 11592,

    MAX_PROUDHOOF_SPAWNS    = 6,
};

struct ProudhoofSpawns
{
    uint32 uiEntry;
    float fX, fY, fZ, fO;
};

static const ProudhoofSpawns aProudhoofSpawns[MAX_PROUDHOOF_SPAWNS] =
{
    { NPC_RISEN_LONGRUNNER,     3970.342f, 5769.431f, 72.759f, 0.549f },
    { NPC_RISEN_LONGRUNNER,     3987.955f, 5790.864f, 74.124f, 4.443f },
    { NPC_RISEN_LONGRUNNER,     3981.751f, 5767.377f, 71.785f, 1.508f },
    { NPC_GHOSTLY_SAGE,         3995.641f, 5773.730f, 71.079f, 2.772f },
    { NPC_GHOSTLY_SAGE,         3973.069f, 5783.232f, 74.131f, 5.856f },
    { NPC_COMMANDER_STEELJAW,   3880.034f, 5719.530f, 66.578f, 1.048f },
};

struct npc_proudhoofAI : public npc_escortAI
{
    npc_proudhoofAI(Creature* pCreature) : npc_escortAI(pCreature) { Reset(); }

    uint32 m_uiCleaveTimer;

    void Reset() override
    {
        m_uiCleaveTimer = urand(2000, 5000);
    }

    void Aggro(Unit* /*pWho*/) override
    {
        // random chance of saying aggro
        if (!urand(0, 10))
            DoScriptText(SAY_AGGRO, m_creature);
    }

    void ReceiveAIEvent(AIEventType eventType, Unit* /*pSender*/, Unit* pInvoker, uint32 uiMiscValue) override
    {
        if (eventType == AI_EVENT_START_ESCORT && pInvoker->GetTypeId() == TYPEID_PLAYER)
        {
            // remove npc flags and set factions
            m_creature->RemoveFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER);
            m_creature->SetFactionTemporary(FACTION_ESCORT_H_NEUTRAL_ACTIVE, TEMPFACTION_RESTORE_RESPAWN);

            // change faction to the guards as well
            CreatureList lGuardsList;
            GetCreatureListWithEntryInGrid(lGuardsList, m_creature, NPC_CARAVAN_GUARD, 20.0f);
            for (CreatureList::const_iterator itr = lGuardsList.begin(); itr != lGuardsList.end(); ++itr)
            {
                if (!(*itr)->IsAlive())
                    continue;

                (*itr)->SetFactionTemporary(FACTION_ESCORT_H_NEUTRAL_ACTIVE, TEMPFACTION_RESTORE_RESPAWN);
            }

            // start escort
            Start(true, (Player*)pInvoker, GetQuestTemplateStore(uiMiscValue));
        }
    }

    void JustSummoned(Creature* pSummoned) override
    {
        pSummoned->AI()->AttackStart(m_creature);
    }

    void JustRespawned() override
    {
        // reset stand state if required
        m_creature->SetFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER);
    }

    void WaypointReached(uint32 uiPointId) override
    {
        switch (uiPointId)
        {
            case 1:
                if (Player* pPlayer = GetPlayerForEscort())
                {
                    if (Creature* pGuard = GetClosestCreatureWithEntry(m_creature, NPC_CARAVAN_GUARD, 10.0f))
                        m_creature->SetFacingToObject(pGuard);

                    DoScriptText(SAY_QUEST_INTRO, m_creature, pPlayer);
                }
                break;
            case 2:
                DoScriptText(SAY_QUEST_START, m_creature);
                break;
            case 11:
                DoScriptText(SAY_AMBUSH, m_creature);
                break;
            case 12:
                for (uint8 i = 0; i < MAX_PROUDHOOF_SPAWNS - 1; ++i)
                    m_creature->SummonCreature(aProudhoofSpawns[i].uiEntry, aProudhoofSpawns[i].fX, aProudhoofSpawns[i].fY, aProudhoofSpawns[i].fZ, aProudhoofSpawns[i].fO, TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 30000);
                break;
            case 13:
                DoScriptText(SAY_AMBUSH_COMPLETE, m_creature);
                break;
            case 19:
                DoScriptText(SAY_FINAL_BATTLE, m_creature);
                break;
            case 20:
                m_creature->SummonCreature(aProudhoofSpawns[5].uiEntry, aProudhoofSpawns[5].fX, aProudhoofSpawns[5].fY, aProudhoofSpawns[5].fZ, aProudhoofSpawns[5].fO, TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 30000);
                break;
            case 21:
                if (Player* pPlayer = GetPlayerForEscort())
                    pPlayer->RewardPlayerAndGroupAtEventExplored(QUEST_WE_STRIKE, m_creature);
                break;
            case 22:
                DoScriptText(SAY_QUEST_END, m_creature);
                if (Player* pPlayer = GetPlayerForEscort())
                    m_creature->SetFacingToObject(pPlayer);
                break;
        }
    }

    void UpdateEscortAI(const uint32 uiDiff) override
    {
        if (!m_creature->SelectHostileTarget() || !m_creature->GetVictim())
            return;

        if (m_uiCleaveTimer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature->GetVictim(), SPELL_FORCEFUL_CLEAVE) == CAST_OK)
                m_uiCleaveTimer = urand(4000, 8000);
        }
        else
            m_uiCleaveTimer -= uiDiff;

        DoMeleeAttackIfReady();
    }
};

UnitAI* GetAI_npc_proudhoof(Creature* pCreature)
{
    return new npc_proudhoofAI(pCreature);
}

bool QuestAccept_npc_proudhoof(Player* pPlayer, Creature* pCreature, const Quest* pQuest)
{
    if (pQuest->GetQuestId() == QUEST_WE_STRIKE)
    {
        pCreature->AI()->SendAIEvent(AI_EVENT_START_ESCORT, pPlayer, pCreature, pQuest->GetQuestId());
        return true;
    }

    return false;
}

/*######
## npc_orphaned_mammoth_calf
######*/

enum
{
    SPELL_MAMMOTH_CALL_CREDIT   = 46231,
    SOUND_ID_QUEST_COMPLETE     = 9917,

    NPC_KHUNOK_THE_BEHEMOTH     = 25862,
};

struct npc_orphaned_mammoth_calfAI : public ScriptedPetAI
{
    npc_orphaned_mammoth_calfAI(Creature* pCreature) : ScriptedPetAI(pCreature) { Reset(); }

    bool m_bIsComplete;

    void Reset() override
    {
        m_bIsComplete = false;
    }

    void MoveInLineOfSight(Unit* pWho) override
    {
        if (!m_bIsComplete && pWho->GetTypeId() == TYPEID_UNIT && pWho->GetEntry() == NPC_KHUNOK_THE_BEHEMOTH && m_creature->IsWithinDistInMap(pWho, 30.0f))
        {
            if (!m_creature->GetOwner())
                return;

            m_bIsComplete = true;
            pWho->CastSpell(m_creature->GetOwner(), SPELL_MAMMOTH_CALL_CREDIT, TRIGGERED_OLD_TRIGGERED);
            pWho->PlayDirectSound(SOUND_ID_QUEST_COMPLETE);
            pWho->HandleEmote(EMOTE_ONESHOT_MOUNTSPECIAL);
        }

        ScriptedPetAI::MoveInLineOfSight(pWho);
    }
};

UnitAI* GetAI_npc_orphaned_mammoth_calf(Creature* pCreature)
{
    return new npc_orphaned_mammoth_calfAI(pCreature);
}

struct MammothTrapBoreanAI : public GameObjectAI
{
    MammothTrapBoreanAI(GameObject* go) : GameObjectAI(go) {}

    void OnLootStateChange(Unit* user) override
    {
        if (m_go->GetLootState() == GO_JUST_DEACTIVATED)
            m_go->GetMap()->ScriptsStart(SCRIPT_TYPE_GAMEOBJECT_TEMPLATE, m_go->GetEntry(), user, m_go);
    }
};

// 45742 - Plant Warsong Banner
struct PlantWarsongBanner : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool/* strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->IsAlive() || target->GetEntry() != 25430)
            return SPELL_FAILED_BAD_TARGETS;

        if (!spell->GetCaster()->HasAura(45760))
            return SPELL_FAILED_CASTER_AURASTATE;

        return SPELL_CAST_OK;
    }

    void OnCast(Spell* spell) const override
    {
        if (Unit* target = spell->m_targets.getUnitTarget())
        {
            if (target->IsCreature())
            {
                static_cast<Creature*>(target)->RegisterHitBySpell(spell->m_spellInfo->Id);
                target->CastSpell(spell->GetCaster(), 45744, TRIGGERED_OLD_TRIGGERED);
            }
        }
    }
};

enum
{
    SAY_SPECIMEN = -1000581,
};

// 46704 - Raelorasz Fireball
struct RaeloraszFireball : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        if (Unit* caster = spell->GetCaster())
            DoScriptText(SAY_SPECIMEN, caster);

        Unit* target = spell->GetUnitTarget();
        target->CastSpell(nullptr, SPELL_COMPLETE_IMMOLATION, TRIGGERED_OLD_TRIGGERED);
        target->SetStandState(UNIT_STAND_STATE_DEAD);
        static_cast<Creature*>(target)->ForcedDespawn(10000);
    }
};

enum
{
    // for quest 11730
    SPELL_ULTRASONIC_SCREWDRIVER        = 46023,
    SPELL_REPROGRAM_KILL_CREDIT         = 46027,

    NPC_COLLECT_A_TRON                  = 25793,
    SPELL_SUMMON_COLLECT_A_TRON         = 46034,

    NPC_DEFENDO_TANK                    = 25758,
    SPELL_SUMMON_DEFENDO_TANK           = 46058,

    NPC_SCAVENGE_A8                     = 25752,
    SPELL_SUMMON_SCAVENGE_A8            = 46063,

    NPC_SCAVENGE_B6                     = 25792,
    SPELL_SUMMON_SCAVENGE_B6            = 46066,

    NPC_SENTRY_BOT                      = 25753,
    SPELL_SUMMON_SENTRY_BOT             = 46068,
};

// 46023 - The Ultrasonic Screwdriver
struct TheUltrasonicScrewdriver : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        std::vector<uint32> targets = {NPC_COLLECT_A_TRON, NPC_DEFENDO_TANK, NPC_SCAVENGE_A8, NPC_SCAVENGE_B6, NPC_SENTRY_BOT};
        if (!target || std::find(targets.begin(), targets.end(), target->GetEntry()) == targets.end())
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        if (target->IsCorpse())
        {
            uint32 newSpellId = 0;

            switch (target->GetEntry())
            {
                case NPC_COLLECT_A_TRON: newSpellId = SPELL_SUMMON_COLLECT_A_TRON; break;
                case NPC_DEFENDO_TANK: newSpellId = SPELL_SUMMON_DEFENDO_TANK; break;
                case NPC_SCAVENGE_A8: newSpellId = SPELL_SUMMON_SCAVENGE_A8; break;
                case NPC_SCAVENGE_B6: newSpellId = SPELL_SUMMON_SCAVENGE_B6; break;
                case NPC_SENTRY_BOT: newSpellId = SPELL_SUMMON_SENTRY_BOT; break;
            }

            if (const SpellEntry* spellInfo = GetSpellStore()->LookupEntry<SpellEntry>(newSpellId))
            {
                caster->CastSpell(target, spellInfo->Id, TRIGGERED_OLD_TRIGGERED);

                if (Pet* pet = caster->FindGuardianWithEntry(spellInfo->EffectMiscValue[effIdx]))
                    pet->CastSpell(caster, SPELL_REPROGRAM_KILL_CREDIT, TRIGGERED_OLD_TRIGGERED);

                static_cast<Creature*>(target)->ForcedDespawn();
            }
        }
    }
};

enum
{
    SPELL_ARCANE_CHAINS                 = 45611,
    SPELL_ARCANE_CHAINS_CHANNEL         = 45630,
    SPELL_SUMMON_CHAINS_CHARACTER       = 45625,                // triggers 45626
    SPELL_ENSLAVED_ARCANE_CHAINS        = 45632,                // chain visual on spawned mob

    NPC_BERYL_SORCERER                  = 25316,
    NPC_CAPTURED_BERYL_SORCERER         = 25474,
};

// 45611 - Arcane Chains
struct ArcaneChainsBorean : public SpellScript, public AuraScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || target->GetEntry() != NPC_BERYL_SORCERER || target->GetHealthPercent() > 30.0f) // only for wounded creatures
            return SPELL_FAILED_BAD_IMPLICIT_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0 || !apply)
            return;

        Unit* caster = aura->GetCaster();
        Unit* target = aura->GetTarget();
        if (!caster || !caster->IsPlayer() || !target->IsCreature())
            return;

        // spawn the captured sorcerer, apply dummy aura on the summoned and despawn
        target->CastSpell(caster, SPELL_SUMMON_CHAINS_CHARACTER, TRIGGERED_OLD_TRIGGERED);
        if (target->AI())
        {
            target->AI()->SetCombatScriptStatus(true);
            target->AI()->SetMeleeEnabled(false);
            target->SetTarget(nullptr);
        }
        static_cast<Creature*>(target)->ForcedDespawn(1000);
    }
};

// 45625 - Arcane Chains: Character Force Cast
struct ArcaneChainsCharacterForceCast : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        Unit* target = spell->GetUnitTarget();
        if (!target || effIdx != EFFECT_INDEX_0)
            return;

        target->CastSpell(spell->GetCaster(), spell->m_spellInfo->CalculateSimpleValue(effIdx), TRIGGERED_OLD_TRIGGERED);
    }
};

// 45626 - Arcane Chains: Summon Chained Mage Hunter
struct ACSummonChainedMageHunter : public SpellScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        Unit* caster = spell->GetCaster();

        summon->SelectLevel(caster->GetLevel());
        summon->SetFactionTemporary(caster->GetFaction());
        summon->CastSpell(caster, SPELL_ENSLAVED_ARCANE_CHAINS, TRIGGERED_OLD_TRIGGERED); // 45632 - Enslaved Arcane Chains: Character Force Cast
        summon->GetMotionMaster()->MoveFollow(caster, summon->GetDistance(caster), M_PI_F, true);
    }
};

// 46368 - Blow Cenarion Horn
struct BlowCenarionHorn : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        if (!spell->m_targets.getUnitTargetGuid().IsCreatureOrVehicle() || spell->m_targets.getUnitTargetGuid().GetEntry() != 25804) // Harold Lane
            return SPELL_FAILED_BAD_TARGETS;
        return SPELL_CAST_OK;
    }

    void OnSpellCastResultOverride(SpellCastResult& result, uint32& param1, uint32& param2) const override
    {
        if (result == SPELL_FAILED_BAD_TARGETS)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_23;
        }
    }
};

void AddSC_borean_tundra()
{
    Script* pNewScript = new Script;
    pNewScript->Name = "npc_nesingwary_trapper";
    pNewScript->GetAI = &GetAI_npc_nesingwary_trapper;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_oil_stained_wolf";
    pNewScript->GetAI = &GetAI_npc_oil_stained_wolf;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_sinkhole_kill_credit";
    pNewScript->GetAI = &GetAI_npc_sinkhole_kill_credit;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_lurgglbr";
    pNewScript->GetAI = &GetAI_npc_lurgglbr;
    pNewScript->pQuestAcceptNPC = &QuestAccept_npc_lurgglbr;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_nexus_drake_hatchling";
    pNewScript->GetAI = &GetAI_npc_nexus_drake_hatchling;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_scourged_flamespitter";
    pNewScript->GetAI = &GetAI_npc_scourged_flamespitter;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_bonker_togglevolt";
    pNewScript->GetAI = &GetAI_npc_bonker_togglevolt;
    pNewScript->pQuestAcceptNPC = &QuestAccept_npc_bonker_togglevolt;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_jenny";
    pNewScript->GetAI = &GetAI_npc_jenny;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_seaforium_depth_charge";
    pNewScript->GetAI = &GetAI_npc_seaforium_depth_charge;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_mootoo_the_younger";
    pNewScript->GetAI = &GetAI_npc_mootoo_the_youngerAI;
    pNewScript->pQuestAcceptNPC = &QuestAccept_npc_mootoo_the_younger;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_storm_totem";
    pNewScript->pNpcSpellClick = &NpcSpellClick_npc_storm_totem;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_proudhoof";
    pNewScript->GetAI = &GetAI_npc_proudhoof;
    pNewScript->pQuestAcceptNPC = &QuestAccept_npc_proudhoof;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "npc_orphaned_mammoth_calf";
    pNewScript->GetAI = &GetAI_npc_orphaned_mammoth_calf;
    pNewScript->RegisterSelf();

    pNewScript = new Script;
    pNewScript->Name = "go_mammoth_trap_borean";
    pNewScript->GetGameObjectAI = &GetNewAIInstance<MammothTrapBoreanAI>;
    pNewScript->RegisterSelf();

    RegisterSpellScript<ThrowWolfBait>("spell_throw_wolf_bait");
    RegisterSpellScript<CaptureTriggerNexusDrake>("spell_capture_trigger_nexus_drake");
    RegisterSpellScript<DrakeTurnInNexusDrake>("spell_drake_turn_in_nexus_drake");
    RegisterSpellScript<PlantWarsongBanner>("spell_plant_warsong_banner");
    RegisterSpellScript<HasEatenRecently>("spell_has_eaten_recently");
    RegisterSpellScript<ArcaneChainsBorean>("spell_arcane_chains_borean");
    RegisterSpellScript<ArcaneChainsCharacterForceCast>("spell_arcane_chains_character_force_cast");
    RegisterSpellScript<ACSummonChainedMageHunter>("spell_ac_summon_chained_mage_hunter");
    RegisterSpellScript<DrakeHarpoonBorean>("spell_drake_harpoon_borean");
    RegisterSpellScript<RedDragonblood>("spell_red_dragonblood");
    RegisterSpellScript<SubduedBorean>("spell_subdued_borean");
    RegisterSpellScript<RaeloraszFireball>("spell_raelorasz_fireball");
    RegisterSpellScript<ReinforcedNetBorean>("spell_reinforced_net_borean");
    RegisterSpellScript<CratesCarried>("spell_crates_carried");
    RegisterSpellScript<TheUltrasonicScrewdriver>("spell_ultrasonic_screwdriver");
    RegisterSpellScript<BlowCenarionHorn>("spell_blow_cenarion_horn");
    RegisterSpellScript<SeaforiumDepthChargeExplosion>("spell_seaforium_depth_charge_explosion");
}
