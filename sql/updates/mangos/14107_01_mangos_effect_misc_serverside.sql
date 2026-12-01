ALTER TABLE db_version CHANGE COLUMN required_14106_01_mangos_creature_immunity_flags required_14107_01_mangos_effect_misc_serverside bit;

-- what the base points of each effect stand for (enum SpellEffectBasePointsAffect)
ALTER TABLE `spell_template` ADD COLUMN `EffectMiscServerside1` int(11) unsigned NOT NULL DEFAULT '0' AFTER `AttributesServerside`;
ALTER TABLE `spell_template` ADD COLUMN `EffectMiscServerside2` int(11) unsigned NOT NULL DEFAULT '0' AFTER `EffectMiscServerside1`;
ALTER TABLE `spell_template` ADD COLUMN `EffectMiscServerside3` int(11) unsigned NOT NULL DEFAULT '0' AFTER `EffectMiscServerside2`;

-- summons of property 121 with base points (battle standards, wards, npc totems, Anti-Magic Zone): the base points are the health of the summon
UPDATE `spell_template` SET `EffectMiscServerside1`=1 WHERE `Id` IN(8832,11086,12506,15869,23034,23035,23538,23539,24262,32194,32764,34980,38780,43302,47131,51052,57532); -- SpellEffectBasePointsAffect::HEALTH

-- Darion's Anti-Magic Zone (summon property 647): the base points are the health of the summon
UPDATE `spell_template` SET `EffectMiscServerside1`=1 WHERE `Id`=52893; -- SpellEffectBasePointsAffect::HEALTH

-- Inferno, Curse of Doom Effect, The Etymidian's Call: the base points are a creature level
UPDATE `spell_template` SET `EffectMiscServerside1`=5 WHERE `Id` IN(1122,18662,52066); -- SpellEffectBasePointsAffect::CREATURE_LEVEL

-- Initial Proto-Drake: the base points (80) are not a ride spell, the summoner boards the drake with the default ride spell
UPDATE `spell_template` SET `EffectMiscServerside1`=5 WHERE `Id`=54952; -- SpellEffectBasePointsAffect::CREATURE_LEVEL

-- Winterfin First Responder (Winterfin Horn of Distress): the base points are a creature level, the horn calls one responder
UPDATE `spell_template` SET `EffectMiscServerside1`=5 WHERE `Id`=48739; -- SpellEffectBasePointsAffect::CREATURE_LEVEL

-- Stoneclaw Totem TEST, Magma Totem TEST (summon property 1381): the base points are the health of the summon
UPDATE `spell_template` SET `EffectMiscServerside1`=1 WHERE `Id` IN(23789,61904); -- SpellEffectBasePointsAffect::HEALTH

