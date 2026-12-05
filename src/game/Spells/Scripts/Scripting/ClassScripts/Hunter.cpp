/*
* This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
*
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

#include "Spells/Scripts/SpellScript.h"
#include "Spells/SpellAuras.h"
#include "Spells/SpellMgr.h"

// 19185 - Entrapment
struct Entrapment : public AuraScript
{
    SpellAuraProcResult OnProc(Aura* /*aura*/, ProcExecutionData& procData) const override
    {
        if (procData.spell)
            procData.triggerOriginalCaster = procData.spell->GetTrueCaster()->GetObjectGuid();
        return SPELL_AURA_PROC_OK;
    }
};

// 1515 - Tame Beast
struct TameBeast : public SpellScript, public AuraScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* target = spell->m_targets.getUnitTarget();
        if (!target)
            return SPELL_FAILED_BAD_IMPLICIT_TARGETS;
        if (target->GetLevel() > spell->GetCaster()->GetLevel())
            return SPELL_FAILED_HIGHLEVEL;
        return SPELL_CAST_OK;
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() == EFFECT_INDEX_0 && apply)
            if (Unit* caster = aura->GetCaster()) // Wotlk - sniff - adds 1000 threat
                aura->GetTarget()->AddThreat(caster, 1000.0f, false, GetSpellSchoolMask(aura->GetSpellProto()), aura->GetSpellProto());
    }
};

// 34026 - Kill Command
struct KillCommand : public SpellScript
{
    void OnHit(Spell* spell, SpellMissInfo /*missInfo*/) const override
    {
        if (spell->GetCaster()->HasAura(37483)) // Improved Kill Command - Item set bonus
            spell->GetCaster()->CastSpell(nullptr, 37482, TRIGGERED_OLD_TRIGGERED);// Exploited Weakness
    }
};

// 34477 - Misdirection
struct Misdirection : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool/* strict*/) const override
    {
        // Patch 2.3.0 (2007-11-13):
        // Misdirection: If a Hunter attempts to use this ability on a target which already has an active Misdirection, the spell will fail to apply due to a more powerful spell already being in effect.
        if (Unit* target = spell->m_targets.getUnitTarget())
        {
            if (target->HasAura(35079))
                return SPELL_FAILED_AURA_BOUNCED;
            if (target->IsMounted())
                return SPELL_FAILED_NOT_ON_MOUNTED;
        }

        return SPELL_CAST_OK;
    }
};

// 34501 - Expose Weakness
struct ExposeWeakness : public AuraScript
{
    int32 OnAuraValueCalculate(AuraCalcData& data, int32 value) const override
    {
        if (data.caster)
            value = (data.caster->GetStat(STAT_AGILITY) * value) / 100;

        return value;
    }
};

struct WyvernSting : public AuraScript
{
    int32 OnDurationCalculate(WorldObject const* caster, Unit const* target, int32 duration) const override
    {
        // PVP DR example
        if (target && caster->IsControlledByPlayer() && target->IsPlayerControlled())
            return 6000;
        return duration;
    }
};

struct Disengage : public SpellScript
{
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        if (!spell->GetCaster()->IsInCombat())
            return SPELL_FAILED_CASTER_AURASTATE;

        return SPELL_CAST_OK;
    }
};

struct RoarOfSacrifice : public AuraScript
{
    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        Unit* pet = aura->GetCaster();
        Unit* target = aura->GetTarget();
        if (!pet)
            return SPELL_AURA_PROC_OK;

        int32 damage = procData.damage;
        target->CastCustomSpell(pet, 67481, &damage, nullptr, nullptr, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL | TRIGGERED_HIDE_CAST_IN_COMBAT_LOG);
        return SPELL_AURA_PROC_OK;
    }
};

struct RapidRecuperationPeriodic : public AuraScript
{
    void OnPeriodicTrigger(Aura* aura, PeriodicTriggerData& data) const override
    {
        Unit* target = aura->GetTarget();
        data.basePoints[0] = target->GetPower(POWER_MANA) * aura->GetAmount() / 100;
    }
};

struct RapidKilling : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (!apply)
            return;

        Unit* target = aura->GetTarget();
        if (Player* player = dynamic_cast<Player*>(target))
        {
            if (Aura* aura = player->GetKnownTalentRankAuraById(2131, EFFECT_INDEX_1)) // Rapid Recuperation talent
            {
                uint32 spellId = 0;
                switch (aura->GetId())
                {
                    case 53228: spellId = 56654; break; // Rank 1
                    case 53232: spellId = 58882; break; // Rank 2
                }
                target->CastSpell(nullptr, spellId, TRIGGERED_OLD_TRIGGERED);
            }
        }
    }
};

struct ExplosiveShot : public AuraScript
{
    int32 OnAuraValueCalculate(AuraCalcData& data, int32 value) const override
    {
        if (data.caster)
            value += int32(data.caster->GetTotalAttackPowerValue(RANGED_ATTACK) * 14 / 100);
        return value;
    }

    void OnPeriodicDummy(Aura* aura) const override
    {
        if (Unit* caster = aura->GetCaster())
        {
            int32 amount = aura->GetAmount();
            caster->CastCustomSpell(aura->GetTarget(), 53352, &amount, nullptr, nullptr, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL | TRIGGERED_HIDE_CAST_IN_COMBAT_LOG, nullptr, aura);
        }
    }
};

struct LockAndLoad : public AuraScript
{
    bool OnCheckProc(Aura* aura, ProcExecutionData& /*data*/) const override
    {
        if (aura->GetTarget()->HasAura(67544)) // Lock and Load Marker
            return false;
        return true;
    }

    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        if (!procData.spellInfo || aura->GetEffIndex() != EFFECT_INDEX_0)
            return SPELL_AURA_PROC_OK;

        if (procData.spellInfo->IsFitToFamilyMask(0x00000018) && (procData.procFlags & PROC_FLAG_ON_TRAP_ACTIVATION) != 0)
            if (!roll_chance_i(aura->GetAmount())) // eff 0 chance
                return SPELL_AURA_PROC_FAILED;

        if (procData.spellInfo->IsFitToFamilyMask(0x0800000000000000, 0x00024000) && (procData.procFlags & PROC_FLAG_DEAL_HARMFUL_PERIODIC) != 0)
            if (Aura* secondEffectAura = aura->GetHolder()->m_auras[EFFECT_INDEX_1]) // should never fail
                if (!roll_chance_i(secondEffectAura->GetAmount())) // eff 0 chance
                    return SPELL_AURA_PROC_FAILED;

        return SPELL_AURA_PROC_OK;
    }
};

struct LockAndLoadTrigger : public SpellScript
{
    void OnCast(Spell* spell) const override
    {
        spell->AddPrecastSpell(67544);
    }
};

// 53241 - Marked For Death
struct MarkedForDeathHunter : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() == EFFECT_INDEX_0)
        {
            aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_SPELL_DAMAGE_DONE, apply);
            aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_MELEE_DAMAGE_DONE, apply);
        }
    }

    void OnDamageCalculate(Aura* aura, Unit* /*attacker*/, Unit* victim, int32& /*advertisedBenefit*/, float& totalMod) const override
    {
        // Hunter's Mark
        if (victim->GetAura(SPELL_AURA_MOD_STALKED, SPELLFAMILY_HUNTER, uint64(0x0000000000000400)))
            totalMod *= (aura->GetModifier()->m_amount + 100.0f) / 100.0f;
    }
};

// 56826 - Glyph of Steady Shot
struct GlyphOfSteadyShot : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() == EFFECT_INDEX_0)
            aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_MELEE_DAMAGE_DONE, apply);
    }

    void OnDamageCalculate(Aura* aura, Unit* /*attacker*/, Unit* victim, int32& /*advertisedBenefit*/, float& totalMod) const override
    {
        // Steady Shot - Serpent Sting
        if (victim->GetAura(SPELL_AURA_PERIODIC_DAMAGE, SPELLFAMILY_HUNTER, uint64(0x0000000000004000)))
            totalMod *= (aura->GetModifier()->m_amount + 100.0f) / 100.0f;
    }
};

// 56842 - Glyph of Trueshot Aura
struct GlyphOfTrueshotAura : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_CRIT_CHANCE, apply);
    }

    void OnCritChanceCalculate(Aura* aura, Unit const* target, float& chance, SpellEntry const* spellInfo) const override
    {
        // has trueshot aura
        if (aura->GetTarget()->GetAura(SPELL_AURA_MOD_RANGED_ATTACK_POWER_PCT, SPELLFAMILY_HUNTER, aura->GetAuraSpellClassMask().Flags))
            chance += aura->GetModifier()->m_amount;
    }
};

// 3044 - Arcane Shot
struct ArcaneShotHunter : public SpellScript
{
    void OnSuccessfulFinish(Spell* spell) const override
    {
        if (Aura* glyph = spell->GetCaster()->GetAura(56841, EFFECT_INDEX_0)) // Glyph of Arcane Shot
        {
            int32 refund = spell->GetPowerCost() * glyph->GetAmount() / 100;
            spell->GetCaster()->CastCustomSpell(nullptr, 61389, &refund, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
    }
};

// 34701 - Random Aggro
struct RandomAggroSnakeTrap : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (effIdx != EFFECT_INDEX_0)
            return;

        Unit* target = spell->GetUnitTarget();
        Unit* snake = spell->GetCaster();

        if (!target || !snake)
            return;

        if (snake->CanAttack(target) && snake->IsVisibleForOrDetect(target, target, true))
        {
            if (snake->AI())
                snake->AI()->AttackStart(target);
        }
    }
};

// 19572, 19573 - Improved Mend Pet
struct ImprovedMendPet : public AuraScript
{
    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        if (!roll_chance_i(aura->GetModifier()->m_amount))
            return SPELL_AURA_PROC_FAILED;

        procData.triggeredSpellId = 24406;
        procData.triggerTarget = procData.target;
        return SPELL_AURA_PROC_OK;
    }
};

// 2649 - Growl
struct GrowlHunterPet : public SpellScript
{
    void OnCast(Spell* spell) const override
    {
        // Silverback: the pet heals itself on every Growl, hit or miss
        Unit* caster = spell->GetCaster();
        if (caster->HasAura(62765))
            caster->CastSpell(nullptr, 62801, TRIGGERED_OLD_TRIGGERED);
        else if (caster->HasAura(62764))
            caster->CastSpell(nullptr, 62800, TRIGGERED_OLD_TRIGGERED);
    }
};

// TODO: some evidence tbc pet growl scales with hunter AP

// 19678 - Tame Adult Plainstrider
struct TamingPetRodAura : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        Unit* caster = aura->GetCaster();
        Unit* target = aura->GetTarget();

        if (!target->IsCreature())
            return;

        Creature* creature = static_cast<Creature*>(target);

        if (apply)
        {
            if (caster && caster->IsPlayer())
                creature->GetMotionMaster()->MoveFollow(caster, PET_FOLLOW_DIST, PET_FOLLOW_ANGLE);   
        }
        else
        {
            if (aura->GetRemoveMode() != AURA_REMOVE_BY_DEATH && aura->GetRemoveMode() != AURA_REMOVE_BY_DELETE)
                creature->ForcedDespawn();
        }
    }
};

void LoadHunterScripts()
{
    RegisterSpellScript<Entrapment>("spell_entrapment");
    RegisterSpellScript<TameBeast>("spell_tame_beast");
    RegisterSpellScript<KillCommand>("spell_kill_command");
    RegisterSpellScript<Misdirection>("spell_misdirection");
    RegisterSpellScript<ExposeWeakness>("spell_expose_weakness");
    RegisterSpellScript<WyvernSting>("spell_wyvern_sting");
    RegisterSpellScript<Disengage>("spell_disengage_hunter");
    RegisterSpellScript<RoarOfSacrifice>("spell_roar_of_sacrifice");
    RegisterSpellScript<RapidRecuperationPeriodic>("spell_rapid_recuperation_periodic");
    RegisterSpellScript<RapidKilling>("spell_rapid_killing");
    RegisterSpellScript<ExplosiveShot>("spell_explosive_shot");
    RegisterSpellScript<LockAndLoad>("spell_lock_and_load");
    RegisterSpellScript<LockAndLoadTrigger>("spell_lock_and_load_trigger");
    RegisterSpellScript<MarkedForDeathHunter>("spell_marked_for_death_hunter");
    RegisterSpellScript<GlyphOfSteadyShot>("spell_glyph_of_steady_shot");
    RegisterSpellScript<GlyphOfTrueshotAura>("spell_glyph_of_trueshot_aura");
    RegisterSpellScript<ArcaneShotHunter>("spell_arcane_shot_hunter");
    RegisterSpellScript<RandomAggroSnakeTrap>("spell_random_aggro_snake_trap");
    RegisterSpellScript<ImprovedMendPet>("spell_improved_mend_pet");
    RegisterSpellScript<GrowlHunterPet>("spell_growl_hunter_pet");
    RegisterSpellScript<TamingPetRodAura>("spell_taming_pet_rod");
}
