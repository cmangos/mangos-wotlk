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
#include "AI/ScriptDevAI/base/CombatAI.h"
#include "AI/ScriptDevAI/ScriptDevAIMgr.h"

// 55090 - Scourge Strike
struct ScourgeStrike : public SpellScript
{
    void OnHit(Spell* spell, SpellMissInfo missInfo) const override
    {
        uint32 count = 0;
        Unit* target = spell->GetUnitTarget();
        Unit::SpellAuraHolderMap const& auras = target->GetSpellAuraHolderMap();
        for (const auto& aura : auras)
        {
            if (aura.second->GetSpellProto()->Dispel == DISPEL_DISEASE &&
                aura.second->GetCasterGuid() == spell->GetCaster()->GetObjectGuid())
                ++count;
        }

        if (count)
        {
            int32 bp = count * spell->CalculateSpellEffectValue(EFFECT_INDEX_2, target) * spell->GetTotalTargetDamage() / 100;
            if (bp)
                spell->GetCaster()->CastCustomSpell(target, 70890, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
    }
};

// 46584 - Raise Dead
struct RaiseDeadDk : public SpellScript
{
    void OnSpellCastResultOverride(SpellCastResult& result, uint32& param1, uint32& param2) const override
    {
        if (result == SPELL_FAILED_BAD_TARGETS)
            param1 = SPELL_FAILED_CUSTOM_ERROR_11;
    }

    bool OnCheckTarget(const Spell* spell, Unit* target, SpellEffectIndex eff) const override
    {
        if (eff == EFFECT_INDEX_1)
        {
            Unit* caster = spell->GetCaster();
            if (target->IsTrivialForTarget(caster))
                return false;

            if (target->GetDeathState() != CORPSE)
                return false;

            if (target->GetCreatureType() != CREATURE_TYPE_HUMANOID)
                return false;
        }

        return true;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (effIdx == EFFECT_INDEX_2) // reagent consuming version
            if (spell->GetTargetList().size() > 1) // more than caster is hit
                return;

        Unit* caster = spell->GetCaster();
        uint32 spellId = caster->HasAura(52143) ? 52150 : 46585; // Master of Ghouls talent
        if (effIdx == EFFECT_INDEX_2) // corpse dust version
        {
            if (caster->CastSpell(nullptr, 48289, TRIGGERED_IGNORE_GCD) == SPELL_CAST_OK)
            {
                Position pos = Pet::GetPetSpawnPosition(caster);
                caster->CastSpell(pos.x, pos.y, pos.z, spellId, TRIGGERED_OLD_TRIGGERED);
            }
            else
                caster->RemoveSpellCooldown(*spell->m_spellInfo, true);
        }
        else if (effIdx == EFFECT_INDEX_1) // corpse version
            caster->CastSpell(spell->GetUnitTarget(), spellId, TRIGGERED_OLD_TRIGGERED);
    }
};

// 47541 - Death Coil
struct DeathCoilDK : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (effIdx != EFFECT_INDEX_0)
            return;

        uint32 damage = spell->GetDamage();
        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        if (caster->CanAssistSpell(target, spell->m_spellInfo))
        {
            if (!target || target->GetCreatureType() != CREATURE_TYPE_UNDEAD)
                return;

            int32 bp = int32(damage * 1.5f);
            caster->CastCustomSpell(target, 47633, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
        else
        {
            if (Aura* sigil = caster->GetDummyAura(64962))
                damage += sigil->GetAmount();
            int32 bp = damage;
            caster->CastCustomSpell(target, 47632, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
    }
};

// 49194 - Unholy Blight
struct UnholyBlightDK : public AuraScript
{
    bool OnCheckProc(Aura* /*aura*/, ProcExecutionData& data) const override
    {
        // the damage over time is a share of the damage dealt
        return data.damage != 0;
    }

    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        uint32 damagePercent = aura->GetModifier()->m_amount;
        if (Aura* glyphAura = aura->GetTarget()->GetAura(63332, EFFECT_INDEX_0))
            damagePercent += (damagePercent * glyphAura->GetModifier()->m_amount / 100);
        int32 damage = int32(procData.damage * damagePercent / 100);
        // unholy blight DOT
        if (procData.attacker)
            procData.attacker->CastCustomSpell(procData.target, 50536, &damage, nullptr, nullptr, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL | TRIGGERED_HIDE_CAST_IN_COMBAT_LOG);
        return SPELL_AURA_PROC_OK;
    }
};

// 49208 - Reaping
// 49467 - Death Rune Mastery
// 54637 - Blood of the North
struct DeathRuneDK : public AuraScript
{
    bool OnCheckProc(Aura* aura, ProcExecutionData& procData) const override
    {
        if (!procData.spell || !aura->GetTarget()->IsPlayer())
            return false;

        if (aura->GetTarget()->getClass() != CLASS_DEATH_KNIGHT)
            return false;

        return true;
    }

    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        uint8 oldRunesState = procData.spell->GetOldRuneState();
        uint8 newRunesState = procData.spell->GetNewRuneState();
        if (oldRunesState == newRunesState)
            return SPELL_AURA_PROC_OK;

        Player* player = static_cast<Player*>(aura->GetTarget());

	// Death Rune Mastery only: Death Strike or Obliterate
	bool deathRuneMastery =
	    aura->GetId() == 49467 ||  // Rank 1: 33%
	    aura->GetId() == 50033 ||  // Rank 2: 66%
	    aura->GetId() == 50034;    // Rank 3: 100%

	uint32 spellId = procData.spell->m_spellInfo->Id;

	if (deathRuneMastery &&
	    //All ranks of Death Strike
	    spellId != 49998 &&
	    spellId != 49999 &&
	    spellId != 45463 &&
	    spellId != 49923 &&
	    spellId != 49924 &&
	    //All ranks of Obliterate
	    spellId != 49020 &&
	    spellId != 51423 &&
	    spellId != 51424 &&
	    spellId != 51425)
    {
    	return SPELL_AURA_PROC_OK;
    }

for (uint8 i = 0; i < MAX_RUNES; ++i)
{
    uint8 mask = (1 << i);

    if (mask & oldRunesState && !(mask & newRunesState))
    {
        if (deathRuneMastery)
        {
            RuneType baseRune = player->GetBaseRune(i);
            if (baseRune != RUNE_FROST && baseRune != RUNE_UNHOLY)
                continue;
        }

        player->AddRuneByAuraEffect(i, RUNE_DEATH, aura);
    }
}
        aura->ForcePeriodicity(aura->GetModifier()->periodictime);
        return SPELL_AURA_PROC_OK;
    }

    void OnPeriodicDummy(Aura* aura) const override
    {
        Unit* target = aura->GetTarget();
        if (!target->IsPlayer())
            return;

        // timer expired - remove death runes
        static_cast<Player*>(target)->RemoveRunesByAura(aura);
    }
};

// 50452 - Bloodworm
struct Bloodworm : public SpellScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        summon->CastSpell(nullptr, 50453, TRIGGERED_OLD_TRIGGERED);
        summon->CastSpell(nullptr, 52001, TRIGGERED_OLD_TRIGGERED);
        summon->AI()->SetReactState(REACT_DEFENSIVE);
    }
};

// 50453 - Health Leech
struct HealthLeechPassive : public AuraScript
{
    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        int32 heal = procData.damage * 150 / 100; // 1.5x
        aura->GetTarget()->CastCustomSpell(aura->GetTarget()->GetSpawner(), 50454, &heal, nullptr, nullptr, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL);
        return SPELL_AURA_PROC_OK;
    }
};

// 51052 - Anti-Magic Zone
struct AntiMagicZone : public SpellScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        summon->SetFlag(UNIT_FIELD_FLAGS_2, UNIT_FLAG2_HIDE_BODY);
        summon->CastSpell(nullptr, 40031, TRIGGERED_OLD_TRIGGERED);
        if (Unit* caster = spell->GetCaster())
        {
            caster->AddSummonForOnDeathDespawn(summon->GetObjectGuid());

            // the zone absorbs up to its health: the spell value plus twice the caster's attack power
            uint32 health = spell->GetDamage() + 2 * uint32(caster->GetTotalAttackPowerValue(BASE_ATTACK));
            summon->SetLevel(caster->GetLevel());
            summon->SetMaxHealth(health);
            summon->SetHealth(health);
        }
    }
};

// 49158 - Corpse Explosion
struct CorpseExplosionDK : public SpellScript
{
    bool OnCheckTarget(const Spell* spell, Unit* target, SpellEffectIndex eff) const override
    {
        if (eff == EFFECT_INDEX_0) // can be cast on a ghoul
        {
            if (target->IsPlayerControlled() && target->GetOwnerGuid() == spell->GetCaster()->GetObjectGuid() &&
                target->GetEntry() == 26125)
                return true;
        }
        
        if (target->GetDeathState() == CORPSE &&
            (target->GetCreatureTypeMask() & CREATURE_TYPEMASK_MECHANICAL_OR_ELEMENTAL) == 0)
            return true;

        return false;
    }

    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (spell->GetScriptValue() == 1)
            return;

        spell->SetScriptValue(1); // mark as used
        Unit* target = spell->GetUnitTarget();
        if (effIdx == EFFECT_INDEX_0) // ghoul
        {
            target->InterruptNonMeleeSpells(false);
            target->CastSpell(nullptr, 47496, TRIGGERED_NORMAL_COMBAT_CAST);
        }
        else
        {
            int32 damage = spell->CalculateSpellEffectValue(EFFECT_INDEX_0, target);
            spell->GetCaster()->CastCustomSpell(spell->GetUnitTarget(), spell->CalculateSpellEffectValue(EFFECT_INDEX_1, spell->GetUnitTarget()),
                &damage, nullptr, nullptr, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL);
            spell->GetCaster()->CastSpell(spell->GetUnitTarget(), 51270, TRIGGERED_OLD_TRIGGERED);
        }
    }
};

// 47496 - Explode
struct ExplodeGhoulCorpseExplosion : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (effIdx == EFFECT_INDEX_0)
        {
            int32 percentage = spell->CalculateSpellEffectValue(EFFECT_INDEX_2, spell->GetUnitTarget());
            spell->SetDamage(spell->GetCaster()->GetMaxHealth() * percentage / 100);
		}
        else
        {
            spell->SetDamage(spell->GetCaster()->GetMaxHealth());
        }
    }

    void OnSuccessfulFinish(Spell* spell) const override
    {
        // Suicide
        if (spell->GetCaster()->IsAlive())
            spell->GetCaster()->CastSpell(nullptr, 7, TRIGGERED_OLD_TRIGGERED);
        // Set corpse look
        if (spell->GetCaster()->IsCreature())
            static_cast<Creature*>(spell->GetCaster())->ForcedDespawn(500);
    }          
};

// 55078 - Blood Plague
// 55095 - Frost Fever
struct DeathKnightDisease : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (!apply || aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* caster = aura->GetCaster();
        if (!caster)
            return;

        if (caster->GetOverrideScript(7282)) // Crypt Fever and Ebon Plaguebringer
        {
            Aura* chosen = nullptr; // need highest id
            for (Aura* aura : caster->GetAurasByType(SPELL_AURA_OVERRIDE_CLASS_SCRIPTS))
                if (aura->GetModifier()->m_miscvalue == 7282)
                    if (!chosen || chosen->GetId() < aura->GetId())
                        chosen = aura;

            if (chosen)
            {
                uint32 spellId = 0;
                switch (chosen->GetId())
                {
                    // Ebon Plague
                    case 51161: spellId = 51735; break;
                    case 51160: spellId = 51734; break;
                    case 51099: spellId = 51726; break;
                        // Crypt Fever
                    case 49632: spellId = 50510; break;
                    case 49631: spellId = 50509; break;
                    case 49032: spellId = 50508; break;
                    default: break;
                }

                if (spellId)
                    caster->CastSpell(aura->GetTarget(), spellId, TRIGGERED_OLD_TRIGGERED);
            }
        }
    }
};

// 65142 - Crypt Fever
struct CryptFeverServerside : public AuraScript
{
    int32 OnAuraValueCalculate(AuraCalcData& data, int32 value) const override
    {
        if (data.effIdx == EFFECT_INDEX_1)
        {
            if (data.caster)
            {
                Aura* aura = data.target->GetAura(51735, EFFECT_INDEX_1);
                if (!aura)
                    aura = data.target->GetAura(51734, EFFECT_INDEX_1);
                if (!aura)
                    aura = data.target->GetAura(51726, EFFECT_INDEX_1);
                if (aura)
                    value = aura->GetAmount();
            }                
        }
        return value;
    }
};

// 42650 - Army of the Dead
struct ArmyOfTheDeadDK : public AuraScript
{
    int32 OnAuraValueCalculate(AuraCalcData& data, int32 value) const override
    {
        if (data.effIdx == EFFECT_INDEX_1)
            value = -int32(data.target->GetParryChance() + data.target->GetDodgeChance());
        return value;
    }
};

// 42651 - Army of the Dead
struct ArmyOfTheDeadGhoul : public SpellScript
{
    void OnSummon(Spell* /*spell*/, Creature* summon) const override
    {
        summon->CastSpell(nullptr, 7398, TRIGGERED_NORMAL_COMBAT_CAST);
        summon->CastSpell(nullptr, 51996, TRIGGERED_OLD_TRIGGERED);
        summon->CastSpell(nullptr, 67561, TRIGGERED_OLD_TRIGGERED); // unk scaling aura
        summon->CastSpell(nullptr, 61697, TRIGGERED_OLD_TRIGGERED);
        summon->AI()->SetFollowMovement(false);
    }
};

// 49018 - Sudden Doom
struct SuddenDoom : public AuraScript
{
    bool OnCheckProc(Aura* aura, ProcExecutionData& /*data*/) const override
    {
        if (aura->GetTarget()->IsPlayer())
            return true;

        return false;
    }

    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        // Death Coil
        uint32 highestDeathCoil = static_cast<Player*>(aura->GetTarget())->LookupHighestLearnedRank(47541);
        if (highestDeathCoil && procData.attacker)
            procData.attacker->CastSpell(procData.victim, highestDeathCoil, TRIGGERED_IGNORE_GCD | TRIGGERED_IGNORE_CURRENT_CASTED_SPELL | TRIGGERED_IGNORE_COSTS);
        return SPELL_AURA_PROC_OK;
    }
};

// 52284 - Will of the Necropolis
struct WillOfTheNecropolis : public AuraScript
{
    void OnAbsorb(Aura* aura, int32& currentAbsorb, int32& remainingDamage, uint32& /*reflectedSpellId*/, int32& /*reflectDamage*/, bool& /*preventedDeath*/, bool& /*dropCharge*/, DamageEffectType /*damageType*/) const override
    {
        currentAbsorb = 0;
        if (aura->GetTarget()->GetHealth() - remainingDamage < aura->GetTarget()->GetMaxHealth() * 35 / 100)
            currentAbsorb = aura->GetAmount() * remainingDamage / 100;
    }
};

// 49145 - Spell Deflection
struct SpellDeflection : public AuraScript
{
    void OnAbsorb(Aura* aura, int32& currentAbsorb, int32& remainingDamage, uint32& reflectedSpellId, int32& reflectDamage, bool& /*preventedDeath*/, bool& /*dropCharge*/, DamageEffectType damageType) const override
    {
        // You have a chance equal to your Parry chance
        if (damageType == SPELL_DIRECT_DAMAGE && roll_chance_f(aura->GetTarget()->GetParryChance()))
            remainingDamage -= remainingDamage * currentAbsorb / 100;
    }
};

// 48707 Anti-Magic Shell
struct AntiMagicShellAbsorbSelf : public AuraScript
{
    void OnAbsorb(Aura* aura, int32& currentAbsorb, int32& remainingDamage, uint32& /*reflectedSpellId*/, int32& /*reflectDamage*/, bool& /*preventedDeath*/, bool& /*dropCharge*/, DamageEffectType /*damageType*/) const override
    {
        // damage absorbed by Anti-Magic Shell energizes the DK with additional runic power.
        // This, if I'm not mistaken, shows that we get back ~2% of the absorbed damage as runic power.
        int32 absorbed = remainingDamage * currentAbsorb / 100;
        int32 regen = absorbed * 2 / 10;
        aura->GetTarget()->CastCustomSpell(nullptr, 49088, &regen, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED, nullptr, aura);
        remainingDamage -= absorbed;
    }
};

// 50462 - Anti-Magic Zone
struct AntiMagicShellZone : public AuraScript
{
    void OnAbsorb(Aura* /*aura*/, int32& currentAbsorb, int32& remainingDamage, uint32& /*reflectedSpellId*/, int32& /*reflectDamage*/, bool& /*preventedDeath*/, bool& /*dropCharge*/, DamageEffectType /*damageType*/) const override
    {
        remainingDamage -= remainingDamage * currentAbsorb / 100;
    }
};

// 50461 - Anti-Magic Zone
struct AntiMagicZoneAbsorb : public AuraScript
{
    void OnAbsorb(Aura* aura, int32& currentAbsorb, int32& remainingDamage, uint32& /*reflectedSpellId*/, int32& /*reflectDamage*/, bool& /*preventedDeath*/, bool& /*dropCharge*/, DamageEffectType damageType) const override
    {
        Unit* auraCaster = aura->GetCaster();
        int32 absorbed = remainingDamage * currentAbsorb / 100;
        int32 canabsorb = auraCaster->GetHealth();
        if (canabsorb < absorbed)
            absorbed = canabsorb;

        remainingDamage -= absorbed;

        uint32 ab_damage = absorbed;
        Unit::DealDamageMods(auraCaster, auraCaster, ab_damage, nullptr, damageType);
        Unit::DealDamage(auraCaster, auraCaster, ab_damage, nullptr, damageType, SPELL_SCHOOL_MASK_SHADOW, nullptr, false);
    }
};

enum DancingRuneWeaponData
{
    SPELL_COPY_WEAPON                   = 63416,
    SPELL_DANCING_RUNE_WEAPON_VISUAL    = 53160,
    SPELL_RUNE_WEAPON_MARK              = 50474,
    SPELL_FAKE_AGGRO_RADIUS_8YD         = 49812, // dummy periodic aura
    SPELL_AGGRO_RADIUS_8YD              = 49813,
    SPELL_RUNE_WEAPON_SCALING_01        = 51905,
    SPELL_RUNE_WEAPON_SCALING_02        = 51906,
    SPELL_DEATH_KNIGHT_PET_SCALING_03   = 61697,

    NPC_DANCING_RUNE_WEAPON             = 27893,
};

struct DancingRuneWeapon : public SpellScript, public AuraScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        Unit* caster = spell->GetCaster();
        summon->CastSpell(caster, SPELL_COPY_WEAPON, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_DANCING_RUNE_WEAPON_VISUAL, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_RUNE_WEAPON_MARK, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_FAKE_AGGRO_RADIUS_8YD, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_RUNE_WEAPON_SCALING_01, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_RUNE_WEAPON_SCALING_02, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_DEATH_KNIGHT_PET_SCALING_03, TRIGGERED_NONE);
        summon->AI()->SetMoveChaseParams(0.f, M_PI_F, false);
    }

    void OnApply(Aura* aura, bool apply) const override
    {
        if (!apply && aura->GetEffIndex() == EFFECT_INDEX_1)
            if (Pet* guardian = aura->GetTarget()->FindGuardianWithEntry(NPC_DANCING_RUNE_WEAPON))
                guardian->ForcedDespawn();
    }

    bool OnCheckProc(Aura* aura, ProcExecutionData& data) const override
    {
        if (aura->GetEffIndex() == EFFECT_INDEX_1)
            return data.spellInfo && data.spellInfo->IsFitToFamily(SPELLFAMILY_DEATHKNIGHT, 0x2002000001402013, 0x1);
        return true;
    }

    SpellAuraProcResult OnProc(Aura* aura, ProcExecutionData& procData) const override
    {
        if (aura->GetEffIndex() == EFFECT_INDEX_1)
        {
            Player* player = dynamic_cast<Player*>(aura->GetTarget());
            Unit* runeWeapon = player->FindGuardianWithEntry(NPC_DANCING_RUNE_WEAPON);
            if (runeWeapon && runeWeapon->GetVictim())
                runeWeapon->CastSpell(runeWeapon->GetVictim(), procData.spellInfo, TRIGGERED_IGNORE_COSTS | TRIGGERED_NORMAL_COMBAT_CAST);
        }
        return SPELL_AURA_PROC_OK;
    }
};

struct FakeAggroRadius8YD : public AuraScript
{
    void OnAuraInit(Aura* aura) const override
    {
        aura->ForcePeriodicity(1000);
    }

    void OnPeriodicDummy(Aura* aura) const override
    {
        aura->GetTarget()->CastSpell(nullptr, SPELL_AGGRO_RADIUS_8YD, TRIGGERED_OLD_TRIGGERED);
    }
};

struct AggroRadius8YD : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        if (effIdx != EFFECT_INDEX_0)
            return;

        Unit* caster = spell->GetCaster();
        Unit* target = spell->GetUnitTarget();
        if (!caster->IsInCombat())
            return;

        if (caster->CanAttack(target))
        {
            if (caster->IsVisibleForOrDetect(target, target, true))
            {
                if (Unit* spawner = caster->GetSpawner())
                {
                    if (spawner->getAttackers().find(target) != spawner->getAttackers().end())
                    {
                        if (caster->GetVictim())
                            caster->AddThreat(target);
                        else
                            caster->AI()->AttackStart(target);
                    }
                }
            }
        }
    }
};

enum SummonGargoyleData
{
    SPELL_RISEN_GHOUL_SPAWN_IN = 47448,
    SPELL_DEATH_KNIGHT_PET_SCALING_01 = 54566,
    SPELL_DEATH_KNIGHT_PET_SCALING_02 = 51996,
    SPELL_AVOIDANCE_PASSIVE = 62137,
    SPELL_TAUNT_GARGOYLE = 37486,

    NPC_GARGOYLE_DK = 27829,

    POINT_ABOVE_TARGET = 1,
};

struct SummonGargoyle : public SpellScript, public AuraScript
{
    void OnSummon(Spell* spell, Creature* summon) const override
    {
        summon->CastSpell(nullptr, SPELL_RISEN_GHOUL_SPAWN_IN, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_DEATH_KNIGHT_PET_SCALING_01, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_DEATH_KNIGHT_PET_SCALING_02, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_DEATH_KNIGHT_PET_SCALING_03, TRIGGERED_NONE);
        summon->CastSpell(nullptr, SPELL_AVOIDANCE_PASSIVE, TRIGGERED_NONE);

        Unit* target = spell->m_targets.getUnitTarget();
        Position pos = target ? target->GetPosition() : spell->GetCaster()->GetPosition();
        pos.z += 15.f;
        summon->SetLevitate(true);
        summon->AI()->SetFollowMovement(false);
        summon->AI()->SetCombatMovement(false);
        summon->AI()->SetCombatScriptStatus(true);
        summon->AI()->SetMeleeEnabled(false);
        summon->GetMotionMaster()->MovePoint(POINT_ABOVE_TARGET, pos, FORCED_MOVEMENT_RUN);
        if (target)
            summon->AddThreat(target, 0.f);
    }

    void OnPeriodicDummy(Aura* aura) const override
    {
        Unit* caster = aura->GetCaster();
        if (!caster)
            return;

        Pet* gargoyle = caster->FindGuardianWithEntry(NPC_GARGOYLE_DK);
        aura->GetTarget()->CastSpell(gargoyle, SPELL_TAUNT_GARGOYLE, TRIGGERED_OLD_TRIGGERED);
    }
};

struct GargoyleDeathKnightAI : public CombatAI
{
    GargoyleDeathKnightAI(Creature* creature) : CombatAI(creature, 0)
    {
        if (creature->GetCreatureInfo()->SpellList)
            creature->SetSpellList(creature->GetCreatureInfo()->SpellList);
        SetRangedMode(true, 40.f, TYPE_FULL_CASTER);
    }

    void MovementInform(uint32 movementType, uint32 data) override
    {
        if (movementType == POINT_MOTION_TYPE && data == POINT_ABOVE_TARGET)
        {
            SetCombatScriptStatus(false);
            m_creature->SetHover(true);
            m_creature->SetAnimTier(AnimTier::Hover);
        }
    }
};

// 49024 - Merciless Combat
struct MercilessCombat : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_SPELL_DAMAGE_DONE, apply);
        aura->GetTarget()->RegisterScriptedLocationAura(aura, SCRIPT_LOCATION_MELEE_DAMAGE_DONE, apply);
    }

    void OnDamageCalculate(Aura* aura, Unit* /*attacker*/, Unit* victim, int32& /*advertisedBenefit*/, float& totalMod) const override
    {
        if (victim->HasAuraState(AURA_STATE_HEALTHLESS_35_PERCENT))
            totalMod *= (100.0f + aura->GetModifier()->m_amount) / 100.0f;
    }
};

// 49202 - Tundra Stalker
struct TundraStalker : public AuraScript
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
        // Frost Fever (target debuff)
        if (victim->GetAura(SPELL_AURA_MOD_MELEE_HASTE, SPELLFAMILY_DEATHKNIGHT, uint64(0x0000000000000000), 0x00000002))
            totalMod *= (aura->GetModifier()->m_amount + 100.0f) / 100.0f;
    }
};

// 50117 - Rage of Rivendare
struct RageOfRivendare : public AuraScript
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
        // Blood Plague (target debuff)
        if (victim->GetAura(SPELL_AURA_PERIODIC_DAMAGE, SPELLFAMILY_DEATHKNIGHT, uint64(0x0200000000000000)))
            totalMod *= (aura->GetModifier()->m_amount + 100.0f) / 100.0f;
    }
};

// 49471 - Glacier Rot
struct GlacierRot : public AuraScript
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
        // Blood Plague (target debuff)
        if (victim->HasAuraHolder([](SpellAuraHolder* holder) { return holder->GetSpellProto()->Dispel == DISPEL_DISEASE; }))
            totalMod *= (aura->GetModifier()->m_amount + 100.0f) / 100.0f;
    }
};

// 48792 - Icebound Fortitude
struct IceboundFortitude : public AuraScript
{
    int32 OnAuraValueCalculate(AuraCalcData& data, int32 value) const override
    {
        if (data.effIdx == EFFECT_INDEX_2)
        {
            if (data.caster)
            {
                if (Aura* aura = data.caster->GetAura(58625, EFFECT_INDEX_0))
                    value = aura->GetAmount();

                if (data.caster->IsPlayer())
                {
                    Player* player = static_cast<Player*>(data.caster);
                    uint32 defValue = uint32(player->GetSkillValue(SKILL_DEFENSE)) + player->GetRatingBonusValue(CR_DEFENSE_SKILL);
                    if (defValue > 400) // patch 3.0.8 - 35% reduction for 540 def
                        value += int32((defValue - 400) * 0.11);
                }
            }
        }
        return value;
    }
};

// 49020 - Obliterate
struct ObliterateDK : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        // in official data, supposedly removed eff 1 is not removed, effect 0 that worked differently isnt removed, and actual functionality is stored in eff2
        if (effIdx == EFFECT_INDEX_1)
            if (Aura* glyphOfObliterate = spell->GetCaster()->GetAura(58671, EFFECT_INDEX_1))
                spell->SetDamageDoneModifier((float(glyphOfObliterate->GetSpellProto()->CalculateSimpleValue(EFFECT_INDEX_2)) + 100.0f) / 100.0f, EFFECT_INDEX_1);
    }
};

// 69961 - Glyph of Scourge Strike
struct GlyphOfScourgeStrike : public SpellScript
{
    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        SpellEntry const* spellInfo = spell->GetTriggeredByAuraSpellInfo();
        Unit* target = spell->GetUnitTarget();
        auto& auras = target->GetAurasByType(SPELL_AURA_PERIODIC_DAMAGE);
        for (auto& aura : auras)
        {
            // your diseases
            if (aura->GetSpellProto()->Dispel == DISPEL_DISEASE &&
                aura->GetCasterGuid() == spell->GetCaster()->GetObjectGuid())
            {
                int32 increaseAmount = spellInfo->CalculateSimpleValue(EFFECT_INDEX_0);
                int32 maxIncreaseAmount = spellInfo->CalculateSimpleValue(EFFECT_INDEX_1);
                if (aura->GetScriptValue() >= maxIncreaseAmount)
                    return;
                SpellAuraHolder* holder = aura->GetHolder();
                holder->SetAuraMaxDuration(holder->GetAuraMaxDuration() + increaseAmount);
                holder->SetAuraDuration(holder->GetAuraDuration() + increaseAmount);
                holder->SendAuraUpdate(false);
                aura->SetScriptValue(aura->GetScriptValue() + increaseAmount);
            }
        }
    }
};

// 58677 - Glyph of Death's Embrace
struct GlyphOfDeathsEmbrace : public AuraScript
{
    bool OnCheckProc(Aura* /*aura*/, ProcExecutionData& data) const override
    {
        return data.isHeal;
    }
};

enum DkPresenceSpells
{
    SPELL_BLOOD_PRESENCE    = 48266,
    SPELL_FROST_PRESENCE    = 48263,
    SPELL_UNHOLY_PRESENCE   = 48265,

    SPELL_BLOOD_PRESENCE_HEAL = 63611,

    SPELL_FROST_PRESENCE_STAMINA_AND_THREAT = 61261,

    SPELL_UNHOLY_PRESENCE_SPEED = 49772,

    SPELL_IMPROVED_UNHOLY_PRESENCE_RUNE_REGEN       = 63622,
    SPELL_IMPROVED_UNHOLY_PRESENCE_DEATH_RUNE_REGEN = 65095,
};

// 48263 - Frost Presence
struct FrostPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();
        if (apply)
        {
            target->CastSpell(nullptr, SPELL_FROST_PRESENCE_STAMINA_AND_THREAT, TRIGGERED_OLD_TRIGGERED);      
        }
        else
        {
            target->RemoveAurasDueToSpell(SPELL_FROST_PRESENCE_STAMINA_AND_THREAT);
        }

        if (apply)
        {

            Aura* improvedBloodPresence = target->GetAura(50371, EFFECT_INDEX_0);
            if (!improvedBloodPresence)
                improvedBloodPresence = target->GetAura(50365, EFFECT_INDEX_0);

            if (improvedBloodPresence)
            {
                int32 bp = improvedBloodPresence->GetAmount();
                target->CastCustomSpell(target, SPELL_BLOOD_PRESENCE_HEAL, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_BLOOD_PRESENCE_HEAL);

        if (apply)
        {
            Aura* improvedUnholyPresence = target->GetAura(50392, EFFECT_INDEX_0);
            if (!improvedUnholyPresence)
                improvedUnholyPresence = target->GetAura(50391, EFFECT_INDEX_0);

            if (improvedUnholyPresence)
            {
                int32 bp = improvedUnholyPresence->GetAmount();
                target->CastCustomSpell(nullptr, SPELL_UNHOLY_PRESENCE_SPEED, &bp, &bp, &bp, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_UNHOLY_PRESENCE_SPEED);
    }
};

// 48265 - Unholy Presence
struct UnholyPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();
        if (apply)
        {
            target->CastSpell(nullptr, SPELL_UNHOLY_PRESENCE_SPEED, TRIGGERED_OLD_TRIGGERED);
        }
        else
        {
            target->RemoveAurasDueToSpell(SPELL_UNHOLY_PRESENCE_SPEED);
        }

        if (apply)
        {
            Aura* improvedUnholyPresence = target->GetAura(50392, EFFECT_INDEX_0);
            if (!improvedUnholyPresence)
                improvedUnholyPresence = target->GetAura(50391, EFFECT_INDEX_0);

            if (improvedUnholyPresence)
            {
                int32 bp = improvedUnholyPresence->GetSpellProto()->CalculateSimpleValue(EFFECT_INDEX_1);
                target->CastCustomSpell(nullptr, SPELL_IMPROVED_UNHOLY_PRESENCE_RUNE_REGEN, &bp, &bp, &bp, TRIGGERED_OLD_TRIGGERED);
                target->CastCustomSpell(nullptr, SPELL_IMPROVED_UNHOLY_PRESENCE_DEATH_RUNE_REGEN, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
        {
            target->RemoveAurasDueToSpell(SPELL_IMPROVED_UNHOLY_PRESENCE_RUNE_REGEN);
            target->RemoveAurasDueToSpell(SPELL_IMPROVED_UNHOLY_PRESENCE_DEATH_RUNE_REGEN);
        }

        if (apply)
        {
            Aura* improvedBloodPresence = target->GetAura(50371, EFFECT_INDEX_0);
            if (!improvedBloodPresence)
                improvedBloodPresence = target->GetAura(50365, EFFECT_INDEX_0);

            if (improvedBloodPresence)
            {
                int32 bp = improvedBloodPresence->GetAmount();
                target->CastCustomSpell(target, SPELL_BLOOD_PRESENCE_HEAL, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_BLOOD_PRESENCE_HEAL);

        if (apply)
        {
            Aura* improvedFrostPresence = target->GetAura(50385, EFFECT_INDEX_0);
            if (!improvedFrostPresence)
                improvedFrostPresence = target->GetAura(50384, EFFECT_INDEX_0);

            if (improvedFrostPresence)
            {
                int32 bp = improvedFrostPresence->GetAmount();
                int32 bpZero = 0;
                target->CastCustomSpell(target, SPELL_FROST_PRESENCE_STAMINA_AND_THREAT, &bp, &bpZero, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_FROST_PRESENCE_STAMINA_AND_THREAT);
    }
};

// 48266 - Blood Presence
struct BloodPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();
        if (apply)
        {
            target->CastSpell(nullptr, SPELL_BLOOD_PRESENCE_HEAL, TRIGGERED_OLD_TRIGGERED);            
        }
        else
        {
            target->RemoveAurasDueToSpell(SPELL_BLOOD_PRESENCE_HEAL);
        }

        if (apply)
        {
            Aura* improvedFrostPresence = target->GetAura(50385, EFFECT_INDEX_0);
            if (!improvedFrostPresence)
                improvedFrostPresence = target->GetAura(50384, EFFECT_INDEX_0);

            if (improvedFrostPresence)
            {
                int32 bp = improvedFrostPresence->GetAmount();
                int32 bpZero = 0;
                target->CastCustomSpell(target, SPELL_FROST_PRESENCE_STAMINA_AND_THREAT, &bp, &bpZero, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_FROST_PRESENCE_STAMINA_AND_THREAT);

        if (apply)
        {
            Aura* improvedUnholyPresence = target->GetAura(50392, EFFECT_INDEX_0);
            if (!improvedUnholyPresence)
                improvedUnholyPresence = target->GetAura(50391, EFFECT_INDEX_0);

            if (improvedUnholyPresence)
            {
                int32 bp = improvedUnholyPresence->GetAmount();
                target->CastCustomSpell(nullptr, SPELL_UNHOLY_PRESENCE_SPEED, &bp, &bp, &bp, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
            target->RemoveAurasDueToSpell(SPELL_UNHOLY_PRESENCE_SPEED);
    }
};

// 50365, 50371 - Improved Blood Presence
struct ImprovedBloodPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();

        // if presence active: Frost Presence or Unholy Presence
        if (apply && (target->HasAura(SPELL_FROST_PRESENCE) || target->HasAura(SPELL_UNHOLY_PRESENCE)))
        {
            int32 bp = aura->GetModifier()->m_amount;
            target->CastCustomSpell(nullptr, SPELL_BLOOD_PRESENCE_HEAL, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
        else if (!apply && !target->HasAura(SPELL_BLOOD_PRESENCE))
            target->RemoveAurasDueToSpell(SPELL_BLOOD_PRESENCE_HEAL);
    }
};

// 50384, 50385 - Improved Frost Presence
struct ImprovedFrostPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();

        // if presence active: Unholy Presence or Blood Presence
        if (apply && (target->HasAura(SPELL_UNHOLY_PRESENCE) || target->HasAura(SPELL_BLOOD_PRESENCE)))
        {
            int32 bp0 = aura->GetAmount();
            int32 bp1 = 0; // disable threat mod part for not Frost Presence case
            target->CastCustomSpell(nullptr, SPELL_FROST_PRESENCE_STAMINA_AND_THREAT, &bp0, &bp1, nullptr, TRIGGERED_OLD_TRIGGERED);
        }
        else if (!apply && !target->HasAura(SPELL_FROST_PRESENCE))
            target->RemoveAurasDueToSpell(SPELL_FROST_PRESENCE_STAMINA_AND_THREAT);
    }
};

// 50391, 50392 - Improved Unholy Presence
struct ImprovedUnholyPresence : public AuraScript
{
    void OnApply(Aura* aura, bool apply) const override
    {
        if (aura->GetEffIndex() != EFFECT_INDEX_0)
            return;

        Unit* target = aura->GetTarget();

        if (apply)
        {
            if (target->HasAura(SPELL_UNHOLY_PRESENCE)) // if presence active: Unholy Presence
            {
                int32 bp = aura->GetSpellProto()->CalculateSimpleValue(EFFECT_INDEX_1);
                target->CastCustomSpell(nullptr, SPELL_IMPROVED_UNHOLY_PRESENCE_RUNE_REGEN, &bp, &bp, &bp, TRIGGERED_OLD_TRIGGERED);
                target->CastCustomSpell(nullptr, SPELL_IMPROVED_UNHOLY_PRESENCE_DEATH_RUNE_REGEN, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
            if (target->HasAura(SPELL_BLOOD_PRESENCE) || target->HasAura(SPELL_FROST_PRESENCE))
            {
                int32 bp = aura->GetAmount();
                target->CastCustomSpell(nullptr, SPELL_UNHOLY_PRESENCE_SPEED, &bp, nullptr, nullptr, TRIGGERED_OLD_TRIGGERED);
            }
        }
        else
        {
            target->RemoveAurasDueToSpell(SPELL_IMPROVED_UNHOLY_PRESENCE_RUNE_REGEN);
            target->RemoveAurasDueToSpell(SPELL_IMPROVED_UNHOLY_PRESENCE_DEATH_RUNE_REGEN);
            if (target->HasAura(SPELL_UNHOLY_PRESENCE_SPEED) && !target->HasAura(SPELL_UNHOLY_PRESENCE))
                target->RemoveAurasDueToSpell(SPELL_UNHOLY_PRESENCE_SPEED);
        }
    }
};

// 48743 - Death Pact
struct DeathPactDk : public SpellScript
{
    // Note: There is an indication that a selected target might not be necessary
    SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
    {
        Unit* caster = spell->GetCaster();
        if (!caster->IsPlayer())
            return SPELL_FAILED_ERROR;

        ObjectGuid selectionGuid = static_cast<Player*>(caster)->GetSelectionGuid();
        if (!selectionGuid)
            return SPELL_FAILED_OUT_OF_RANGE;

        Pet* target = caster->GetMap()->GetPet(selectionGuid);
        // alive
        if (!target || target->IsDead())
            return SPELL_FAILED_TARGETS_DEAD;
        // undead
        if (target->GetCreatureType() != CREATURE_TYPE_UNDEAD)
            return SPELL_FAILED_BAD_TARGETS;
        // owned
        if (target->GetOwnerGuid() != caster->GetObjectGuid())
            return SPELL_FAILED_UNKNOWN;

        float dist = GetSpellRadius(sSpellRadiusStore.LookupEntry(spell->m_spellInfo->EffectRadiusIndex[EFFECT_INDEX_1]));
        if (!target->IsWithinDistInMap(caster, dist))
            return SPELL_FAILED_OUT_OF_RANGE;

        return SPELL_CAST_OK;
    }

    void OnSpellCastResultOverride(SpellCastResult& result, uint32& param1, uint32& param2) const override
    {
        if (result == SPELL_FAILED_UNKNOWN)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_52;
        }
        else if (result == SPELL_FAILED_BAD_TARGETS)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_53;
        }
        else if (result == SPELL_FAILED_OUT_OF_RANGE)
        {
            result = SPELL_FAILED_CUSTOM_ERROR;
            param1 = SPELL_FAILED_CUSTOM_ERROR_54;
        }
    }

     bool OnCheckTarget(const Spell* spell, Unit* target, SpellEffectIndex effIdx) const override
     {
         if (effIdx != EFFECT_INDEX_1)
             return true;

         Unit* caster = spell->GetCaster();
         if (!caster->IsPlayer())
             return false;

         ObjectGuid selectionGuid = static_cast<Player*>(caster)->GetSelectionGuid();
         if (!selectionGuid)
             return false;

         return target->GetObjectGuid() == selectionGuid;
     }

    void OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
    {
        Unit* target = spell->GetUnitTarget();
        if (effIdx != EFFECT_INDEX_2 || !target)
            return;

        spell->SetDamage(spell->GetDamage() * target->GetMaxHealth() / 100);
    }
};

void LoadDeathKnightScripts()
{
    RegisterSpellScript<ScourgeStrike>("spell_scourge_strike_dk");
    RegisterSpellScript<RaiseDeadDk>("spell_dk_raise_dead");
    RegisterSpellScript<DeathCoilDK>("spell_dk_death_coil");
    RegisterSpellScript<UnholyBlightDK>("spell_dk_unholy_blight");
    RegisterSpellScript<DeathRuneDK>("spell_death_rune_dk");
    RegisterSpellScript<Bloodworm>("spell_bloodworm");
    RegisterSpellScript<HealthLeechPassive>("spell_health_leech_passive");
    RegisterSpellScript<AntiMagicZone>("spell_anti_magic_zone");
    RegisterSpellScript<CorpseExplosionDK>("spell_dk_corpse_explosion");
    RegisterSpellScript<ExplodeGhoulCorpseExplosion>("spell_explode_ghoul_corpse_explosion");
    RegisterSpellScript<DeathKnightDisease>("spell_death_knight_disease");
    RegisterSpellScript<CryptFeverServerside>("spell_crypt_fever_serverside");
    RegisterSpellScript<ArmyOfTheDeadDK>("spell_army_of_the_dead_dk");
    RegisterSpellScript<ArmyOfTheDeadGhoul>("spell_army_of_the_dead_ghoul");
    RegisterSpellScript<SuddenDoom>("spell_sudden_doom");
    RegisterSpellScript<WillOfTheNecropolis>("spell_will_of_the_necropolis");
    RegisterSpellScript<DancingRuneWeapon>("spell_dancing_rune_weapon");
    RegisterSpellScript<FakeAggroRadius8YD>("spell_fake_aggro_radius_8yd");
    RegisterSpellScript<AggroRadius8YD>("spell_aggro_radius_8yd");
    RegisterSpellScript<SummonGargoyle>("spell_summon_gargoyle");
    RegisterSpellScript<SpellDeflection>("spell_spell_deflection");
    RegisterSpellScript<AntiMagicShellAbsorbSelf>("spell_anti_magic_shell_absorb_self");
    RegisterSpellScript<AntiMagicShellZone>("spell_anti_magic_shell_zone");
    RegisterSpellScript<AntiMagicZoneAbsorb>("spell_anti_zone_absorb");
    RegisterSpellScript<MercilessCombat>("spell_merciless_combat");
    RegisterSpellScript<TundraStalker>("spell_tundra_stalker");
    RegisterSpellScript<RageOfRivendare>("spell_rage_of_rivendare");
    RegisterSpellScript<GlacierRot>("spell_glacier_rot");
    RegisterSpellScript<IceboundFortitude>("spell_icebound_fortitude");
    RegisterSpellScript<ObliterateDK>("spell_obliterate_dk");
    RegisterSpellScript<GlyphOfScourgeStrike>("spell_glyph_of_scourge_strike");
    RegisterSpellScript<GlyphOfDeathsEmbrace>("spell_glyph_of_deaths_embrace");

    RegisterSpellScript<FrostPresence>("spell_frost_presence");
    RegisterSpellScript<UnholyPresence>("spell_unholy_presence");
    RegisterSpellScript<BloodPresence>("spell_blood_presence");
    RegisterSpellScript<ImprovedBloodPresence>("spell_improved_blood_presence");
    RegisterSpellScript<ImprovedFrostPresence>("spell_improved_frost_presence");
    RegisterSpellScript<ImprovedUnholyPresence>("spell_improved_unholy_presence");

    RegisterSpellScript<DeathPactDk>("spell_death_pact_dk");

    Script* pNewScript = new Script;
    pNewScript->Name = "npc_gargoyle_dk";
    pNewScript->GetAI = &GetNewAIInstance<GargoyleDeathKnightAI>;
    pNewScript->RegisterSelf();
}
