ALTER TABLE db_version CHANGE COLUMN required_14108_01_mangos_event_name required_14110_01_mangos_creature_model_data bit;

DROP TABLE IF EXISTS `creature_model_data`;
CREATE TABLE `creature_model_data` (
  `ModelDataId` mediumint(8) unsigned NOT NULL DEFAULT '0',
  `BoundingRadius` float NOT NULL DEFAULT '0',
  `CombatReach` float NOT NULL DEFAULT '0',
  `SpeedWalk` float NOT NULL DEFAULT '0' COMMENT 'yards per second, 0 = 2.5',
  `SpeedRun` float NOT NULL DEFAULT '0' COMMENT 'yards per second, 0 = 7',
  PRIMARY KEY (`ModelDataId`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8;

ALTER TABLE `creature_model_info`
  DROP COLUMN `bounding_radius`,
  DROP COLUMN `combat_reach`,
  DROP COLUMN `SpeedWalk`,
  DROP COLUMN `SpeedRun`;
