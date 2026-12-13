/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */
#ifndef GAME_LIBRARY_H
#define GAME_LIBRARY_H


#include <GraphicsDefs.h>
#include <String.h>

#include <set>
#include <vector>


class BBitmap;


/*!	Why a game shown can not be played: it is shown sleeping, and the
	child is told so in a friendly way when choosing it.
*/
enum GameTrouble {
	kGameOK,
	kGameTooHeavy,		// a console too much for this computer
	kGameDidNotStart,	// the emulator could not open it
};


struct Game {
			BString				name;		// shown, from the file name
			BString				path;
			BString				core;		// path of the libretro core
			BString				system;		// "NES", "Game Boy"...
			BString				saveBase;	// saves, without extension
			rgb_color			color;		// tile color without a cover
			BBitmap*			cover;		// may be NULL
			bool				arcade;		// needs a coin before Start
			bool				native;		// a Haiku program, see .gioco
			GameTrouble			trouble;
};


/*!	The games in ~/Giochi (one file each), with a cover picture of the same
	name (.png or .jpg) when there is one, and the core that runs them.
*/
class GameLibrary {
public:
								GameLibrary();
								~GameLibrary();

			void				Scan();

			int32				CountGames() const { return fGames.size(); }
			const Game&			GameAt(int32 index) const
									{ return fGames[index]; }
			// it failed to start: it sleeps until SalaGiochi starts again
			void				SetDidNotStart(int32 index);

			const char*			Directory() const
									{ return fDirectory.String(); }

private:
			void				_Clear();
			BString				_FindCore(const char* name) const;

			BString				fDirectory;
			BString				fSaveDirectory;
			std::vector<BString> fCoreDirectories;
			std::vector<Game>	fGames;
			std::set<BString>	fDidNotStart;	// paths
};


#endif	// GAME_LIBRARY_H
