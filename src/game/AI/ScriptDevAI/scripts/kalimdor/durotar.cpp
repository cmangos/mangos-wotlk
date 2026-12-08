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
SDName: Durotar
SD%Complete: 100
SDComment: Quest support: 5441
SDCategory: Durotar
EndScriptData */

/* ContentData
npc_lazy_peon
EndContentData */

#include "AI/ScriptDevAI/include/sc_common.h"
#include "Spells/SpellAuras.h"

/*######
## npc_lazy_peon
######*/

enum
{
    SAY_PEON_AWOKEN      = -1000795,

    SOUND_PEON_WORK      = 6197,
    SOUND_PEON_AWAKE_1   = 6292,
    SOUND_PEON_AWAKE_2   = 6294,

    SPELL_PEON_SLEEP     = 17743,
    SPELL_AWAKEN_PEON    = 19938,

    NPC_SLEEPING_PEON    = 10556,
    GO_LUMBERPILE        = 175784,
};

struct npc_lazy_peonAI : public ScriptedAI
{
    npc_lazy_peonAI(Creature* pCreature) : ScriptedAI(pCreature)
    {
        Reset();
    }

    uint32 m_uiSleepTimer;  //Time, until the npc goes to sleep
    uint32 m_uiWakeTimer;   //Time, until the npc wakes up on its own
    uint32 m_uiChopTimer;   //Time, until the npc stops chopping at the tree
    uint32 m_uiKneelTimer;  //Time, delay kneeling to allow sound to finish playing
    uint32 m_uiGetUpTimer;  //Time, npc stays at the pile so kneel animation can finish
    bool m_bIsAtPile;
    float m_fSpawnO;

    void RestartWakeTimer()
    {
        m_uiWakeTimer = urand(100000, 120000);  //Random wakeup timer 1m40s to 2m, retail times unknown, 2m is duration of sleep aura
        m_uiSleepTimer = 0;                     //Ensure only one of the two timers is running at any given time
    }

    void RestartSleepTimer()
    {
        m_uiSleepTimer = 80000;     //Go to sleep after 1m20s, confirmed blizzlike
        m_uiWakeTimer = 0;          //Ensure only one of the two timers is running at any given time
    }

    void Reset() override
    {
        RestartWakeTimer();
        m_uiGetUpTimer = 0;
        m_uiKneelTimer = 0;
        m_uiChopTimer = 0;
        m_bIsAtPile = false;
    }

    void Awaken(Unit* pInvoker)
    {
        if (pInvoker->GetTypeId() == TYPEID_PLAYER)
        {
            DoScriptText(SAY_PEON_AWOKEN, m_creature, pInvoker);
            m_creature->PlayDistanceSound(urand(0, 1) ? SOUND_PEON_AWAKE_1 : SOUND_PEON_AWAKE_2);
            m_creature->SetWalk(false); //peon will run if awoken by player
            ((Player*)pInvoker)->KilledMonsterCredit(m_creature->GetEntry(), m_creature->GetObjectGuid());
        }
        else
            m_creature->SetWalk(true); //peon will walk if awoken on its own

        m_creature->RemoveAurasDueToSpell(SPELL_PEON_SLEEP);
        RestartSleepTimer();
        GoLumberPile();
    }

    void GoLumberPile()
    {
        if (GameObject* pLumber = GetClosestGameObjectWithEntry(m_creature, GO_LUMBERPILE, 15.0f))
        {
            float fX, fY, fZ;
            pLumber->GetContactPoint(m_creature, fX, fY, fZ, CONTACT_DISTANCE);
            m_creature->HandleEmote(EMOTE_STATE_NONE); //cancel chopping
            m_creature->GetMotionMaster()->MovePoint(1, fX, fY, fZ);
            m_uiChopTimer = 0;
            m_uiKneelTimer = 2500; //timer duration guessed, true retail time unknown
        }
        else
            script_error_log("No GameObject of entry %u was found in range or something really bad happened.", GO_LUMBERPILE);
    }

    void MovementInform(uint32 uiMotionType, uint32 uiPointId) override
    {
        if (uiMotionType == POINT_MOTION_TYPE && uiPointId)
        {
            switch (uiPointId)
            {
                case 1: //lumber pile
                {
                    m_creature->SetWalk(true);
                    m_bIsAtPile = true;
                    break;
                }
                case 2: //spawn
                {
                    m_creature->GetMotionMaster()->MoveIdle();
                    m_creature->HandleEmote(EMOTE_STATE_NONE);
                    m_creature->SetFacingTo(m_fSpawnO);
                    DoCastSpellIfCan(m_creature, SPELL_PEON_SLEEP);
                    RestartWakeTimer();
                    break;
                }
            }
        }
        else if (uiMotionType == WAYPOINT_MOTION_TYPE)
        {
            //tree
            m_creature->GetMotionMaster()->MoveIdle();
            m_creature->PlayDistanceSound(SOUND_PEON_WORK);
            m_creature->HandleEmote(EMOTE_STATE_WORK_CHOPWOOD);
            m_uiChopTimer = urand(25000, 30000); //timer duration guessed, true retail time unknown
        }
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (m_uiGetUpTimer)
        {
            if (m_uiGetUpTimer <= uiDiff)
            {
                m_uiGetUpTimer = 0;
                m_creature->HandleEmote(EMOTE_STATE_NONE);
                m_creature->GetMotionMaster()->MoveWaypoint();
                m_bIsAtPile = false;
            }
            else
                m_uiGetUpTimer -= uiDiff;
        }

        if (m_uiKneelTimer)
        {
            if (m_uiKneelTimer <= uiDiff)
            {
                if (m_bIsAtPile)
                {
                    m_uiKneelTimer = 0;
                    m_creature->HandleEmote(EMOTE_ONESHOT_KNEEL);
                    m_uiGetUpTimer = 3000; //timer duration guessed, true retail time unknown
                }
                else
                    m_uiKneelTimer = 1; //guarantee it's checked again on next update
            }
            else
                m_uiKneelTimer -= uiDiff;
        }

        if (m_uiChopTimer)
        {
            if (m_uiChopTimer <= uiDiff)
            {
                m_uiChopTimer = 0;
                GoLumberPile();
            }
            else
                m_uiChopTimer -= uiDiff;
        }

        if (m_uiSleepTimer)
        {
            if (m_uiSleepTimer <= uiDiff)
            {
                float fX, fY, fZ;
                m_creature->GetRespawnCoord(fX, fY, fZ, &m_fSpawnO);
                m_uiSleepTimer = 0;
                m_creature->GetMotionMaster()->MovePoint(2, fX, fY, fZ);
                m_bIsAtPile = false;
                m_uiGetUpTimer = 0;
                m_uiKneelTimer = 0;
                m_uiChopTimer = 0;
            }
            else
                m_uiSleepTimer -= uiDiff;
        }

        if (m_uiWakeTimer)
        {
            if (m_uiWakeTimer <= uiDiff)
                Awaken(m_creature);
            else
            {
                //reapply aura if it fell off while the peon was unloaded
                if (!m_creature->HasAura(SPELL_PEON_SLEEP))
                    DoCastSpellIfCan(m_creature, SPELL_PEON_SLEEP);
                //decrement timer
                m_uiWakeTimer -= uiDiff;
            }
        }
    }
};

UnitAI* GetAI_npc_lazy_peon(Creature* pCreature)
{
    return new npc_lazy_peonAI(pCreature);
}

// 19938 - Awaken Peon
struct AwakenPeon : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target || !target->HasAura(SPELL_PEON_SLEEP))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        if (npc_lazy_peonAI* peonAI = dynamic_cast<npc_lazy_peonAI*>(spell->GetUnitTarget()->AI()))
            peonAI->Awaken(spell->GetCaster());
    }
};

enum
{
    // quest 25461 - Trollin' For Volunteers
    NPC_TROLL_CITIZEN                   = 40257,
    NPC_TROLL_CITIZEN_ALT               = 40256,
    SPELL_MOTIVATE_TROLL_CITIZEN        = 75086,            // summons Troll Volunteer 40264
    SPELL_MOTIVATE_TROLL_CITIZEN_ALT    = 75088,            // summons Troll Volunteer 40260
    SPELL_PERSUADED_TROLL               = 75107,
    SPELL_PERSUADED_TROLL_CREDIT        = 75106,

    // quest 25229 - A Few Good Gnomes
    NPC_GNOME_CITIZEN                   = 39623,
    NPC_GNOME_CITIZEN_ALT               = 39253,
    SPELL_MOTIVATE_GNOME_CITIZEN        = 73943,            // summons Motivated Citizen 39466
    SPELL_MOTIVATE_GNOME_CITIZEN_ALT    = 74080,            // summons Motivated Citizen 39624
    SPELL_PERSUADED_GNOME               = 73955,
    SPELL_PERSUADED_GNOME_CREDIT        = 73960,

    SPELL_MOTIVATE_COPY_APPEARANCE      = 73952,
    SPELL_GENERIC_QUEST_INVISIBILITY_2  = 49415,
};

// 75102 - Vol'jin's War Drums
struct VoljinsWarDrums : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        ObjectGuid targetGuid = spell->m_targets.getUnitTargetGuid();
        if (!targetGuid.IsCreatureOrVehicle() || (targetGuid.GetEntry() != NPC_TROLL_CITIZEN && targetGuid.GetEntry() != NPC_TROLL_CITIZEN_ALT))
            return SPELL_FAILED_BAD_TARGETS;
        if (spell->GetCaster()->IsPlayer())
        {
            // trollin for volunteers
            if (static_cast<Player*>(spell->GetCaster())->IsCurrentQuest(25461, 1))
                return SPELL_CAST_OK;
            else
            {
                return SPELL_FAILED_CUSTOM_ERROR;
            }
        }
        return SPELL_FAILED_CASTER_AURASTATE; // should never happen
    }

    void OnSpellCastResultOverride(SpellCastResult& result, uint32& param1, uint32& param2) const override
    {
        if (result == SPELL_FAILED_CUSTOM_ERROR)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_97;
        }
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* target = spell->GetUnitTarget();
        if (!target)
            return;

        // each citizen entry recruits its own volunteer entry
        uint32 spellId = target->GetEntry() == NPC_TROLL_CITIZEN_ALT ? SPELL_MOTIVATE_TROLL_CITIZEN_ALT : SPELL_MOTIVATE_TROLL_CITIZEN;
        spell->GetCaster()->CastSpell(target, spellId, TRIGGERED_OLD_TRIGGERED);
    }
};

// 74035 - Motivate
struct MotivateGnomeCitizen : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        ObjectGuid targetGuid = spell->m_targets.getUnitTargetGuid();
        if (!targetGuid.IsCreatureOrVehicle() || (targetGuid.GetEntry() != NPC_GNOME_CITIZEN && targetGuid.GetEntry() != NPC_GNOME_CITIZEN_ALT))
            return SPELL_FAILED_BAD_TARGETS;
        if (spell->GetCaster()->IsPlayer())
        {
            // A Few Good Gnomes
            if (static_cast<Player*>(spell->GetCaster())->IsCurrentQuest(25229, 1))
                return SPELL_CAST_OK;
            else
            {
                return SPELL_FAILED_CUSTOM_ERROR;
            }
        }
        return SPELL_FAILED_CASTER_AURASTATE; // should never happen
    }

    void OnSpellCastResultOverride(SpellCastResult& result, uint32& param1, uint32& param2) const override
    {
        if (result == SPELL_FAILED_CUSTOM_ERROR)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_96;
        }
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* target = spell->GetUnitTarget();
        if (!target)
            return;

        // each citizen entry recruits its own volunteer entry
        uint32 spellId = target->GetEntry() == NPC_GNOME_CITIZEN_ALT ? SPELL_MOTIVATE_GNOME_CITIZEN_ALT : SPELL_MOTIVATE_GNOME_CITIZEN;
        spell->GetCaster()->CastSpell(target, spellId, TRIGGERED_OLD_TRIGGERED);
    }
};

// 73943, 74080, 75086, 75088 - Motivate
struct MotivateSummonVolunteer : public SpellScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        if (summon->AI())
            summon->AI()->RequestFollow(spell->GetCaster());
    }
};

// 73953, 75078 - Motivate
struct MotivateCitizenLeaves : public SpellScript
{
    void OnInit(Spell* spell) const override
    {
        // the recruited citizen stands where its volunteer appears
        spell->SetFilteringScheme(EFFECT_INDEX_0, true, SCHEME_CLOSEST);
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* citizen = spell->GetUnitTarget();
        if (!citizen)
            return;

        citizen->CastSpell(spell->GetCaster(), SPELL_MOTIVATE_COPY_APPEARANCE, TRIGGERED_OLD_TRIGGERED);
        citizen->CastSpell(nullptr, SPELL_GENERIC_QUEST_INVISIBILITY_2, TRIGGERED_OLD_TRIGGERED);
        static_cast<Creature*>(citizen)->ForcedDespawn();
    }
};

// 73952 - Motivate
struct MotivateCopyAppearance : public AuraScript
{
    uint32 GetAuraScriptCustomizationValue(Aura* aura) const override
    {
        // the volunteer takes the current look of the citizen it replaces
        if (Unit* caster = aura->GetCaster())
            return caster->GetDisplayId();
        return 0;
    }
};

// 73955, 75107 - [DND] Persuaded
struct PersuadedVolunteer : public SpellScript
{
    bool OnCheckTarget(const Spell* /*spell*/, Unit* target, SpellEffectIndex /*eff*/) const override
    {
        // a volunteer is delivered once, while it still follows its recruiter
        return target->GetSpawner() && target->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex /*effIdx*/) const override
    {
        Unit* volunteer = spell->GetUnitTarget();
        if (!volunteer)
            return;

        Unit* recruiter = volunteer->GetSpawner();
        if (!recruiter)
            return;

        uint32 creditSpellId = spell->m_spellInfo->Id == SPELL_PERSUADED_GNOME ? SPELL_PERSUADED_GNOME_CREDIT : SPELL_PERSUADED_TROLL_CREDIT;
        volunteer->CastSpell(recruiter, creditSpellId, TRIGGERED_OLD_TRIGGERED);
        volunteer->GetMotionMaster()->Clear(false, true);
        volunteer->GetMotionMaster()->MoveIdle();
        static_cast<Creature*>(volunteer)->ForcedDespawn(6000);
    }
};

void AddSC_durotar()
{
    Script* pNewScript = new Script;
    pNewScript->Name = "npc_lazy_peon";
    pNewScript->GetAI = &GetAI_npc_lazy_peon;
    pNewScript->RegisterSelf();

    RegisterSpellScript<AwakenPeon>("spell_awaken_peon");
    RegisterSpellScript<VoljinsWarDrums>("spell_voljins_war_drums");
    RegisterSpellScript<MotivateGnomeCitizen>("spell_motivate_gnome_citizen");
    RegisterSpellScript<MotivateSummonVolunteer>("spell_motivate_summon_volunteer");
    RegisterSpellScript<MotivateCitizenLeaves>("spell_motivate_citizen_leaves");
    RegisterSpellScript<MotivateCopyAppearance>("spell_motivate_copy_appearance");
    RegisterSpellScript<PersuadedVolunteer>("spell_persuaded_volunteer");
}
