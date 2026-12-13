/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */
#ifndef GAME_FILES_H
#define GAME_FILES_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>


/*!	What SalaGiochi and "Add games" both need to know about the game files:
	what a zip holds, the name to show, and which files are the same game.
*/

struct ZipEntry {
	BString		name;		// with its folders, as in the zip
	uint32		crc;
	uint32		size;		// uncompressed
};

// the files in a zip, from its central directory (nothing is unpacked)
std::vector<ZipEntry>	ReadZipDirectory(const char* path);

// the CRC-32 of a file, as zip stores it
bool		FileChecksum(const char* path, uint32& crc, off_t& size);

// "Some_Game (Europe) [!].sfc" -> "Some Game"
BString		GameDisplayName(const char* fileName);
// "Some Game (Europe) (Rev 1).sfc" -> "Europe", empty without brackets
BString		GameRegion(const char* fileName);

/*!	A file in the games folder that holds nothing new: the same bytes as
	another one, or a zip whose games are all there unpacked.
*/
struct Duplicate {
	BString		path;
	BString		keptName;	// the file that stays
};

std::vector<Duplicate>	FindDuplicates(const char* directory);

// the name of a file in \a directory with the same game as \a path (the same
// bytes, or the same file inside a zip); empty if there is none
BString		FindIdentical(const char* directory, const char* path);
// the name of another version of the game \a fileName in \a directory: the
// same name for the same console (another region, another revision)
BString		FindOtherVersion(const char* directory, const char* fileName);

// to the Trash of its volume, where Tracker can put it back
status_t	MoveToTrash(const char* path);


#endif	// GAME_FILES_H
