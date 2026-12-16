/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */


#include "Systems.h"

#include <string.h>
#include <strings.h>

#include <Catalog.h>
#include <SupportDefs.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Systems"


static const SystemInfo kSystems[] = {
	{ "nes", "fceumm", "NES", "Nintendo_-_Nintendo_Entertainment_System" },
	{ "fds", "fceumm", "NES", "Nintendo_-_Family_Computer_Disk_System" },
	{ "gb", "gambatte", "Game Boy", "Nintendo_-_Game_Boy" },
	{ "gbc", "gambatte", "Game Boy Color", "Nintendo_-_Game_Boy_Color" },
	{ "gba", "gpsp", "Game Boy Advance", "Nintendo_-_Game_Boy_Advance" },
	{ "md", "picodrive", "Mega Drive", "Sega_-_Mega_Drive_-_Genesis" },
	{ "gen", "picodrive", "Mega Drive", "Sega_-_Mega_Drive_-_Genesis" },
	{ "smd", "picodrive", "Mega Drive", "Sega_-_Mega_Drive_-_Genesis" },
	{ "sms", "picodrive", "Master System", "Sega_-_Master_System_-_Mark_III" },
	{ "gg", "picodrive", "Game Gear", "Sega_-_Game_Gear" },
	{ "32x", "picodrive", "32X", "Sega_-_32X" },
	{ "sfc", "snes9x2005", "Super Nintendo",
		"Nintendo_-_Super_Nintendo_Entertainment_System" },
	{ "smc", "snes9x2005", "Super Nintendo",
		"Nintendo_-_Super_Nintendo_Entertainment_System" },
	{ "zip", "mame2003_plus", B_TRANSLATE_MARK("Arcade"), NULL },
	{ "vec", "vecx", "Vectrex", "GCE_-_Vectrex" },
	{ "cue", "pcsx_rearmed", "PlayStation", "Sony_-_PlayStation" },
	{ "pbp", "pcsx_rearmed", "PlayStation", "Sony_-_PlayStation" },
	{ "chd", "pcsx_rearmed", "PlayStation", "Sony_-_PlayStation" },
	{ "nds", "desmume2015", "Nintendo DS", "Nintendo_-_Nintendo_DS" },
	{ "tic", "tic80", "TIC-80", NULL },
	// a text file: the program to start, then one argument per line
	{ "gioco", NULL, B_TRANSLATE_MARK("Haiku game"), NULL },
	// measured on the AC100: virtualjaguar runs these at 11 to 33 frames a
	// second out of 60
	{ "j64", NULL, "Atari Jaguar", "Atari_-_Jaguar", true },
	{ "jag", NULL, "Atari Jaguar", "Atari_-_Jaguar", true },
	// parallel-n64 (software RDP) on the AC100: Super Mario 64 at about 21
	// frames a second out of 60, with both cores drawing
	{ "z64", NULL, "Nintendo 64", "Nintendo_-_Nintendo_64", true },
	{ "n64", NULL, "Nintendo 64", "Nintendo_-_Nintendo_64", true },
	{ "v64", NULL, "Nintendo 64", "Nintendo_-_Nintendo_64", true },
};


const SystemInfo*
FindSystem(const char* fileName)
{
	const char* dot = strrchr(fileName, '.');
	if (dot == NULL || dot == fileName)
		return NULL;
	for (const SystemInfo& system : kSystems) {
		if (strcasecmp(dot + 1, system.extension) == 0)
			return &system;
	}
	return NULL;
}


bool
IsArcade(const SystemInfo* system)
{
	return system != NULL && system->core != NULL
		&& strcmp(system->core, "mame2003_plus") == 0;
}
