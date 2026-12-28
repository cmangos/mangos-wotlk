ALTER TABLE character_db_version CHANGE COLUMN required_14105_01_characters_playerbot_tables_drop required_14109_01_characters_innodb bit;

ALTER TABLE `character_db_version` ENGINE=InnoDB;
ALTER TABLE `bugreport` ENGINE=InnoDB;
ALTER TABLE `character_spell_cooldown` ENGINE=InnoDB;
ALTER TABLE `event_group_chosen` ENGINE=InnoDB;
ALTER TABLE `game_event_status` ENGINE=InnoDB;
