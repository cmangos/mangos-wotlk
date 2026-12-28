ALTER TABLE logs_db_version CHANGE COLUMN required_14039_01_logs_anticheat required_14109_01_logs_innodb bit;

ALTER TABLE `logs_db_version` ENGINE=InnoDB;
