ALTER TABLE db_version CHANGE COLUMN required_14107_01_mangos_effect_misc_serverside required_14108_01_mangos_event_name bit;

DROP TABLE IF EXISTS event_name;
CREATE TABLE event_name (
`Id` INT(11) NOT NULL COMMENT 'Event Id',
`Name` VARCHAR(200) NOT NULL COMMENT 'Name and use of event',
PRIMARY KEY(`Id`)
);
