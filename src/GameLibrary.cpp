/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */


#include "GameLibrary.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <map>
#include <string.h>
#include <vector>

#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Roster.h>
#include <TranslationUtils.h>

#include "GameFiles.h"
#include "Paths.h"
#include "Systems.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Systems"


static const rgb_color kTileColors[] = {
	{ 232, 96, 76, 255 },
	{ 123, 198, 126, 255 },
	{ 91, 164, 230, 255 },
	{ 180, 139, 224, 255 },
	{ 242, 179, 61, 255 },
	{ 64, 190, 190, 255 },
};


/*!	Names for files whose name can not be changed (the arcade sets), one per
	line in "names.txt" (translated): "supertnk.zip = Super Tank".
*/
static std::map<BString, BString>
read_names(const char* directory)
{
	std::map<BString, BString> names;
	FILE* file = fopen(NamesFile(directory).String(), "r");
	if (file == NULL)
		return names;
	char line[512];
	while (fgets(line, sizeof(line), file) != NULL) {
		BString text(line);
		text.RemoveAll("\n").RemoveAll("\r");
		int32 equals = text.FindFirst('=');
		if (equals <= 0 || text.ByteAt(0) == '#')
			continue;
		BString file;
		BString name;
		text.CopyInto(file, 0, equals);
		text.CopyInto(name, equals + 1, text.Length() - equals - 1);
		file.Trim();
		name.Trim();
		if (!file.IsEmpty() && !name.IsEmpty())
			names[file.ToLower()] = name;
	}
	fclose(file);
	return names;
}


/*!	A zip is an arcade set, unless it holds the game of a console this
	computer can not run (those are shown, sleeping), or one for PicoDrive,
	that opens zips itself (Mega Drive, 32X...).
*/
static const SystemInfo*
zip_system(const char* path, const SystemInfo* arcade)
{
	for (const ZipEntry& entry : ReadZipDirectory(path)) {
		BString leaf(entry.name);
		int32 slash = leaf.FindLast('/');
		if (slash >= 0)
			leaf.Remove(0, slash + 1);
		const SystemInfo* system = FindSystem(leaf.String());
		if (system != NULL && (system->tooHeavy || (system->core != NULL
				&& strcmp(system->core, "picodrive") == 0)))
			return system;
	}
	return arcade;
}


/*!	A zip with the same game as a file next to it (the same name and size
	inside): "Add games" unpacked it, the zip is not shown a second time.
*/
static bool
unpacked_next_to(const char* zip, const char* directory)
{
	bool any = false;
	for (const ZipEntry& entry : ReadZipDirectory(zip)) {
		BString leaf(entry.name);
		int32 slash = leaf.FindLast('/');
		if (slash >= 0)
			leaf.Remove(0, slash + 1);
		const SystemInfo* system = FindSystem(leaf.String());
		if (system == NULL || IsArcade(system))
			continue;
		BPath path(directory, leaf.String());
		BEntry file(path.Path());
		off_t size;
		if (!file.Exists() || file.GetSize(&size) != B_OK
			|| size != (off_t)entry.size)
			return false;
		any = true;
	}
	return any;
}


static BBitmap*
load_cover(const char* directory, const BString& base)
{
	BString places[] = { directory, CoversDirectory(directory) };
	static const char* kExtensions[] = { ".png", ".jpg", ".jpeg" };
	for (const BString& place : places) {
		for (const char* extension : kExtensions) {
			BPath path(place.String());
			BString leaf;
			leaf << base << extension;
			path.Append(leaf.String());
			if (BEntry(path.Path()).Exists())
				return BTranslationUtils::GetBitmap(path.Path());
		}
	}
	return NULL;
}


GameLibrary::GameLibrary()
{
	fDirectory = GamesDirectory();
	fSaveDirectory = SavesDirectory();

	BPath path;

	// the cores: next to the application first, then the add-on folders
	app_info info;
	if (be_app != NULL && be_app->GetAppInfo(&info) == B_OK) {
		BPath appPath(&info.ref);
		BPath parent;
		if (appPath.GetParent(&parent) == B_OK) {
			parent.Append("cores");
			fCoreDirectories.push_back(parent.Path());
		}
	}
	static const directory_which kAddOns[] = {
		B_USER_NONPACKAGED_ADDONS_DIRECTORY,
		B_USER_ADDONS_DIRECTORY,
		B_SYSTEM_NONPACKAGED_ADDONS_DIRECTORY,
		B_SYSTEM_ADDONS_DIRECTORY,
	};
	for (directory_which which : kAddOns) {
		if (find_directory(which, &path) == B_OK) {
			path.Append("libretro");
			fCoreDirectories.push_back(path.Path());
		}
	}
}


GameLibrary::~GameLibrary()
{
	_Clear();
}


void
GameLibrary::Scan()
{
	_Clear();

	std::map<BString, BString> names = read_names(fDirectory.String());
	BDirectory directory(fDirectory.String());
	BEntry entry;
	while (directory.GetNextEntry(&entry, true) == B_OK) {
		if (!entry.IsFile())
			continue;
		char leaf[B_FILE_NAME_LENGTH];
		entry.GetName(leaf);
		const char* dot = strrchr(leaf, '.');
		const SystemInfo* system = FindSystem(leaf);
		if (system == NULL || leaf[0] == '.')
			continue;

		BPath path;
		entry.GetPath(&path);
		if (IsArcade(system)) {
			if (unpacked_next_to(path.Path(), fDirectory.String()))
				continue;
			system = zip_system(path.Path(), system);
		}

		BString core;
		if (system->core != NULL) {
			core = _FindCore(system->core);
			if (core.IsEmpty())
				continue;
		}

		BString base(leaf, dot - leaf);

		Game game;
		auto named = names.find(BString(leaf).ToLower());
		game.name = named != names.end() ? named->second
			: GameDisplayName(leaf);
		game.path = path.Path();
		game.core = core;
		game.system = B_TRANSLATE_NOCOLLECT(system->system);
		game.arcade = IsArcade(system);
		game.native = system->core == NULL && !system->tooHeavy;
		game.trouble = system->tooHeavy ? kGameTooHeavy
			: fDidNotStart.count(game.path) != 0 ? kGameDidNotStart : kGameOK;
		game.saveBase = fSaveDirectory;
		game.saveBase << "/" << base;
		game.cover = load_cover(fDirectory.String(), base);
		fGames.push_back(game);
	}

	// two versions of a game for the same console: their regions tell them
	// apart ("Mario Kart DS (Europe)", "Mario Kart DS (USA, Australia)")
	std::map<BString, int32> sameName;
	for (const Game& game : fGames)
		sameName[BString(game.name).ToLower() << "\t" << game.system]++;
	for (Game& game : fGames) {
		if (sameName[BString(game.name).ToLower() << "\t" << game.system] < 2)
			continue;
		BString region = GameRegion(BPath(game.path.String()).Leaf());
		if (!region.IsEmpty())
			game.name << " (" << region << ")";
	}

	std::sort(fGames.begin(), fGames.end(),
		[](const Game& a, const Game& b) {
			return a.name.ICompare(b.name) < 0;
		});
	for (size_t i = 0; i < fGames.size(); i++)
		fGames[i].color = kTileColors[i % B_COUNT_OF(kTileColors)];
}


void
GameLibrary::SetDidNotStart(int32 index)
{
	if (index < 0 || index >= CountGames())
		return;
	fGames[index].trouble = kGameDidNotStart;
	fDidNotStart.insert(fGames[index].path);
}


void
GameLibrary::_Clear()
{
	for (Game& game : fGames)
		delete game.cover;
	fGames.clear();
}


BString
GameLibrary::_FindCore(const char* name) const
{
	BString leaf(name);
	leaf << "_libretro.so";
	for (const BString& directory : fCoreDirectories) {
		BString path(directory);
		path << "/" << leaf;
		if (BEntry(path.String()).Exists())
			return path;
	}
	return BString();
}
