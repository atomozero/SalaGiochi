/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */


#include "GameFiles.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <map>

#include <Directory.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <Node.h>
#include <Path.h>
#include <Volume.h>

#include "Systems.h"


static uint32
little32(const uint8* bytes)
{
	return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | (uint32)bytes[3] << 24;
}


static uint16
little16(const uint8* bytes)
{
	return bytes[0] | bytes[1] << 8;
}


static BString
leaf_of(const BString& path)
{
	BString leaf(path);
	int32 slash = leaf.FindLast('/');
	if (slash >= 0)
		leaf.Remove(0, slash + 1);
	return leaf;
}


std::vector<ZipEntry>
ReadZipDirectory(const char* path)
{
	std::vector<ZipEntry> entries;
	FILE* file = fopen(path, "rb");
	if (file == NULL)
		return entries;

	// the end of central directory record, in the last 64 KiB (its comment)
	fseek(file, 0, SEEK_END);
	long size = ftell(file);
	long tailSize = std::min<long>(size, 65536 + 22);
	std::vector<uint8> tail(std::max<long>(tailSize, 0));
	fseek(file, size - tailSize, SEEK_SET);
	if (tailSize < 22 || fread(tail.data(), 1, tailSize, file)
			!= (size_t)tailSize) {
		fclose(file);
		return entries;
	}
	long end = -1;
	for (long i = tailSize - 22; i >= 0; i--) {
		if (little32(&tail[i]) == 0x06054b50) {
			end = i;
			break;
		}
	}
	if (end < 0) {
		fclose(file);
		return entries;
	}
	uint32 directorySize = little32(&tail[end + 12]);
	uint32 directoryOffset = little32(&tail[end + 16]);
	if (directorySize > 4 * 1024 * 1024
		|| (long)directoryOffset + (long)directorySize > size) {
		fclose(file);
		return entries;
	}

	std::vector<uint8> directory(directorySize);
	fseek(file, directoryOffset, SEEK_SET);
	bool read = fread(directory.data(), 1, directorySize, file)
		== directorySize;
	fclose(file);
	if (!read)
		return entries;

	for (uint32 at = 0; at + 46 <= directorySize;) {
		if (little32(&directory[at]) != 0x02014b50)
			break;
		uint16 nameLength = little16(&directory[at + 28]);
		if (at + 46 + nameLength > directorySize)
			break;
		ZipEntry entry;
		entry.crc = little32(&directory[at + 16]);
		entry.size = little32(&directory[at + 24]);
		entry.name.SetTo((const char*)&directory[at + 46], nameLength);
		entries.push_back(entry);
		at += 46 + nameLength + little16(&directory[at + 30])
			+ little16(&directory[at + 32]);
	}
	return entries;
}


bool
FileChecksum(const char* path, uint32& crc, off_t& size)
{
	static uint32 table[256];
	static bool tableReady = false;
	if (!tableReady) {
		for (uint32 i = 0; i < 256; i++) {
			uint32 value = i;
			for (int bit = 0; bit < 8; bit++)
				value = (value & 1) != 0 ? 0xedb88320 ^ (value >> 1) : value >> 1;
			table[i] = value;
		}
		tableReady = true;
	}

	FILE* file = fopen(path, "rb");
	if (file == NULL)
		return false;
	uint32 value = 0xffffffff;
	size = 0;
	uint8 buffer[64 * 1024];
	size_t bytes;
	while ((bytes = fread(buffer, 1, sizeof(buffer), file)) > 0) {
		for (size_t i = 0; i < bytes; i++)
			value = table[(value ^ buffer[i]) & 0xff] ^ (value >> 8);
		size += bytes;
	}
	bool ok = ferror(file) == 0;
	fclose(file);
	crc = value ^ 0xffffffff;
	return ok;
}


BString
GameDisplayName(const char* fileName)
{
	BString name(fileName);
	int32 dot = name.FindLast('.');
	if (dot > 0)
		name.Truncate(dot);
	// "Some_Game (Europe) [!]" -> "Some Game"
	int32 bracket = name.FindFirst(" (");
	if (bracket > 0)
		name.Truncate(bracket);
	bracket = name.FindFirst(" [");
	if (bracket > 0)
		name.Truncate(bracket);
	name.ReplaceAll('_', ' ');
	if (name.Length() > 0)
		name.SetByteAt(0, toupper(name.ByteAt(0)));
	return name;
}


BString
GameRegion(const char* fileName)
{
	BString name(fileName);
	int32 open = name.FindFirst(" (");
	if (open < 0)
		return BString();
	int32 close = name.FindFirst(')', open);
	if (close < 0)
		return BString();
	BString region;
	name.CopyInto(region, open + 2, close - open - 2);
	return region;
}


namespace {

struct GameFile {
	BString		name;
	BString		path;
	off_t		size;
	bool		zip;
	bool		checked;	// crc is known
	uint32		crc;
};

}	// namespace


static std::vector<GameFile>
list_games(const char* directory)
{
	std::vector<GameFile> files;
	BDirectory folder(directory);
	BEntry entry;
	while (folder.GetNextEntry(&entry, true) == B_OK) {
		if (!entry.IsFile())
			continue;
		char name[B_FILE_NAME_LENGTH];
		entry.GetName(name);
		if (name[0] == '.' || FindSystem(name) == NULL)
			continue;
		BPath path;
		entry.GetPath(&path);
		GameFile file;
		file.name = name;
		file.path = path.Path();
		entry.GetSize(&file.size);
		BString extension(strrchr(name, '.') + 1);
		file.zip = extension.ToLower() == "zip";
		file.checked = false;
		file.crc = 0;
		files.push_back(file);
	}
	// always the same choice of the file to keep
	std::sort(files.begin(), files.end(),
		[](const GameFile& a, const GameFile& b) {
			return a.name.Compare(b.name) < 0;
		});
	return files;
}


static bool
checksum(GameFile& file)
{
	if (!file.checked) {
		off_t size;
		file.checked = FileChecksum(file.path.String(), file.crc, size);
	}
	return file.checked;
}


/*!	The loose file with the bytes of \a entry, or NULL. */
static GameFile*
unpacked(std::vector<GameFile>& files, const ZipEntry& entry)
{
	for (GameFile& file : files) {
		if (file.zip || file.size != (off_t)entry.size)
			continue;
		if (checksum(file) && file.crc == entry.crc)
			return &file;
	}
	return NULL;
}


std::vector<Duplicate>
FindDuplicates(const char* directory)
{
	std::vector<Duplicate> duplicates;
	std::vector<GameFile> files = list_games(directory);
	std::vector<bool> removed(files.size(), false);

	// the same bytes twice: the first name stays
	for (size_t i = 0; i < files.size(); i++) {
		if (removed[i])
			continue;
		for (size_t j = i + 1; j < files.size(); j++) {
			if (removed[j] || files[j].size != files[i].size
				|| files[j].zip != files[i].zip)
				continue;
			if (checksum(files[i]) && checksum(files[j])
				&& files[i].crc == files[j].crc) {
				removed[j] = true;
				duplicates.push_back({ files[j].path, files[i].name });
			}
		}
	}

	// a zip whose games are all there unpacked (its notes are not games)
	for (size_t i = 0; i < files.size(); i++) {
		if (removed[i] || !files[i].zip)
			continue;
		BString kept;
		int32 games = 0;
		bool all = true;
		for (const ZipEntry& entry : ReadZipDirectory(files[i].path)) {
			const SystemInfo* system = FindSystem(leaf_of(entry.name));
			if (system == NULL || IsArcade(system))
				continue;
			games++;
			GameFile* file = unpacked(files, entry);
			if (file == NULL) {
				all = false;
				break;
			}
			kept = file->name;
		}
		if (games > 0 && all) {
			removed[i] = true;
			duplicates.push_back({ files[i].path, kept });
		}
	}
	return duplicates;
}


BString
FindIdentical(const char* directory, const char* path)
{
	uint32 crc;
	off_t size;
	if (!FileChecksum(path, crc, size))
		return BString();

	for (GameFile& file : list_games(directory)) {
		if (file.zip) {
			for (const ZipEntry& entry : ReadZipDirectory(file.path)) {
				if ((off_t)entry.size == size && entry.crc == crc)
					return file.name;
			}
			if (file.size != size)
				continue;
		} else if (file.size != size)
			continue;
		if (checksum(file) && file.crc == crc)
			return file.name;
	}
	return BString();
}


BString
FindOtherVersion(const char* directory, const char* fileName)
{
	const SystemInfo* system = FindSystem(fileName);
	if (system == NULL || IsArcade(system))
		return BString();
	BString name = GameDisplayName(fileName);

	for (const GameFile& file : list_games(directory)) {
		if (file.name == fileName)
			continue;
		const SystemInfo* other = FindSystem(file.name);
		if (other != NULL && strcmp(other->system, system->system) == 0
			&& GameDisplayName(file.name).ICompare(name) == 0)
			return file.name;
	}
	return BString();
}


status_t
MoveToTrash(const char* path)
{
	BEntry entry(path);
	status_t status = entry.InitCheck();
	if (status != B_OK)
		return status;
	struct stat info;
	if ((status = entry.GetStat(&info)) != B_OK)
		return status;

	BPath trash;
	BVolume volume(info.st_dev);
	if ((status = find_directory(B_TRASH_DIRECTORY, &trash, true, &volume))
			!= B_OK)
		return status;
	BDirectory trashDirectory(trash.Path());

	// a free name there, as Tracker does
	BString leaf = leaf_of(path);
	BString name(leaf);
	for (int32 copy = 1; trashDirectory.Contains(name.String()); copy++) {
		name = leaf;
		name << " " << copy;
	}

	// Tracker restores it from this attribute
	BNode node(&entry);
	node.WriteAttr("_trk/original_path", B_STRING_TYPE, 0, path,
		strlen(path) + 1);
	return entry.MoveTo(&trashDirectory, name.String());
}
