/*
 * Copyright 2026, Andrea Bernardi
 * SPDX-License-Identifier: MIT
 */


#include "OtherScreens.h"

#include <stdlib.h>

#include <Window.h>

#include <Catalog.h>

#include "GameLibrary.h"
#include "Messages.h"
#include "Settings.h"
#include "Style.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Screens"


using namespace Style;


TimeUpView::TimeUpView()
	:
	Screen("time up")
{
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
TimeUpView::Draw(BRect updateRect)
{
	SetScale(LayoutScale());
	BRect bounds = LayoutBounds();
	SetHighColor(kNightLight);
	FillRect(bounds);

	// a few stars
	static const BPoint kStars[] = {
		BPoint(0.11f, 0.11f), BPoint(0.23f, 0.23f), BPoint(0.83f, 0.16f),
		BPoint(0.91f, 0.35f), BPoint(0.16f, 0.72f), BPoint(0.86f, 0.8f)
	};
	for (const BPoint& star : kStars) {
		BPoint center(bounds.Width() * star.x, bounds.Height() * star.y);
		FillRound(this, BRect(center.x - 5, center.y - 5, center.x + 5,
			center.y + 5), 5, (rgb_color){ 255, 224, 138, 255 });
	}

	float centerX = bounds.Width() / 2;
	float top = bounds.Height() / 2 - 210;
	BRect circle(centerX - 90, top, centerX + 90, top + 180);
	FillRound(this, circle.InsetByCopy(-18, -18), 108,
		(rgb_color){ 255, 201, 60, 46 });
	FillRound(this, circle, 90, kSun);
	DrawMoon(this, circle.InsetByCopy(42, 42), kNight, kSun);

	DrawCentered(this, B_TRANSLATE("That's enough playing for today!"), BRect(0, top + 205,
		bounds.right, top + 275), Font(54), kWhite);
	DrawCentered(this,
		B_TRANSLATE("The games will wait for you tomorrow. The game is saved."),
		BRect(0, top + 280, bounds.right, top + 320), Font(26, false),
		(rgb_color){ 207, 224, 245, 255 });

	// the parents can give more time
	DrawParentsButton(this, ParentsButtonFrame(bounds.right - 32));
}


void
TimeUpView::MouseDown(BPoint where)
{
	if (ParentsButtonFrame(LayoutBounds().right - 32).Contains(
			ToLayout(where)))
		Window()->PostMessage(kMsgOpenParents);
}


//	#pragma mark -


SleepingView::SleepingView()
	:
	Screen("sleeping"),
	fTrouble(kGameOK)
{
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
SleepingView::SetGame(const Game& game)
{
	fSystem = game.system;
	fTrouble = game.trouble;
	Invalidate();
}


void
SleepingView::Draw(BRect updateRect)
{
	SetScale(LayoutScale());
	BRect bounds = LayoutBounds();
	SetHighColor(kNightLight);
	FillRect(bounds);

	// a face asleep in a soft glow
	float centerX = bounds.Width() / 2;
	float top = bounds.Height() / 2 - 220;
	BRect face(centerX - 80, top + 50, centerX + 80, top + 210);
	FillRound(this, face.InsetByCopy(-22, -22), 107,
		(rgb_color){ 207, 224, 245, 40 });
	DrawSleepy(this, face, (rgb_color){ 207, 224, 245, 255 }, kNight);

	DrawCentered(this, B_TRANSLATE("Shh, this game is sleeping"),
		BRect(0, top + 235, bounds.right, top + 300), Font(50), kWhite);
	const char* line = fTrouble == kGameTooHeavy
		? B_TRANSLATE("It's too big for this computer. Choose another one!")
		: B_TRANSLATE("Today it doesn't want to wake up. Choose another one!");
	DrawCentered(this, line, BRect(0, top + 305, bounds.right, top + 345),
		Font(26, false), (rgb_color){ 207, 224, 245, 255 });

	// for the grown-ups, smaller
	BString grownUps;
	if (fTrouble == kGameTooHeavy) {
		grownUps = B_TRANSLATE(
			"%system% games need a faster computer than this one.");
		grownUps.ReplaceFirst("%system%", fSystem.String());
	} else {
		grownUps = B_TRANSLATE(
			"The emulator could not open this file.");
	}
	DrawCentered(this, grownUps.String(),
		BRect(0, top + 360, bounds.right, top + 390), Font(18, false), kMist);

	BRect ok(centerX - 60, top + 420, centerX + 60, top + 476);
	FillButton(this, ok, 28, kGreen, kGreenShadow);
	DrawCentered(this, B_TRANSLATE("OK"), ok, Font(30), kWhite);
}


void
SleepingView::MouseDown(BPoint where)
{
	Window()->PostMessage(kMsgCloseSleeping);
}


void
SleepingView::HandleAction(Action action)
{
	Window()->PostMessage(kMsgCloseSleeping);
}


//	#pragma mark -


static const float kHeader = 76;
static const float kLineHeight = 48;


ParentsView::ParentsView(GameLibrary& library, Settings& settings)
	:
	Screen("parents"),
	fLibrary(library),
	fSettings(settings),
	fLine(0),
	fAsking(false),
	fChoice(0)
{
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
ParentsView::Reset(bool askQuestion)
{
	fLine = 0;
	fAsking = askQuestion;
	fChoice = 0;
	if (askQuestion) {
		srand(system_time());
		fQuestion[0] = 3 + rand() % 7;
		fQuestion[1] = 3 + rand() % 7;
		int32 right = fQuestion[0] * fQuestion[1];
		int32 wrong[2] = { right + fQuestion[0], right - fQuestion[1] };
		int32 position = rand() % 3;
		for (int32 i = 0, w = 0; i < 3; i++)
			fAnswers[i] = i == position ? right : wrong[w++];
	}
	Invalidate();
}


BRect
ParentsView::_AnswerFrame(int32 answer) const
{
	BRect bounds = LayoutBounds();
	float left = bounds.Width() / 2 - 300 + answer * 210;
	float top = bounds.Height() / 2;
	return BRect(left, top, left + 180, top + 110);
}


void
ParentsView::_DrawQuestion(BRect bounds)
{
	DrawCentered(this, B_TRANSLATE("For grown-ups: how much is it?"),
		BRect(0, bounds.Height() / 2 - 190, bounds.right,
			bounds.Height() / 2 - 140), Font(28), kInk);
	BString question;
	question << fQuestion[0] << " × " << fQuestion[1];
	DrawCentered(this, question.String(), BRect(0, bounds.Height() / 2 - 130,
		bounds.right, bounds.Height() / 2 - 30), Font(64), kInk);

	for (int32 i = 0; i < 3; i++) {
		BRect frame = _AnswerFrame(i);
		if (i == fChoice)
			FillRound(this, frame.InsetByCopy(-6, -6), 22, kSun);
		FillRound(this, frame, 18, kWhite);
		BString answer;
		answer << fAnswers[i];
		DrawCentered(this, answer.String(), frame, Font(44), kInk);
	}
	DrawCentered(this, B_TRANSLATE("Esc goes back to the games"),
		BRect(0, bounds.bottom - 70, bounds.right, bounds.bottom - 30),
		Font(18, false), kInkSoft);
}


void
ParentsView::_Answer(int32 answer)
{
	if (fAnswers[answer] == fQuestion[0] * fQuestion[1]) {
		fAsking = false;
		Invalidate();
	} else
		Window()->PostMessage(kMsgCloseParents);
}


int32
ParentsView::_CountLines() const
{
	// time, volume, the games, back, exit
	return 2 + fLibrary.CountGames() + 2;
}


BRect
ParentsView::_LineFrame(int32 line) const
{
	BRect bounds = LayoutBounds();
	int32 fitting = (int32)((bounds.Height() - kHeader - 20) / kLineHeight);
	int32 first = 0;
	if (fLine >= fitting)
		first = fLine - fitting + 1;
	float top = kHeader + (line - first) * kLineHeight;
	return BRect(32, top, bounds.right - 32, top + kLineHeight - 6);
}


void
ParentsView::Draw(BRect updateRect)
{
	SetScale(LayoutScale());
	BRect bounds = LayoutBounds();
	SetHighColor(kPaper);
	FillRect(bounds);

	DrawText(this, B_TRANSLATE("Parents' area"), BPoint(32, 50), Font(30),
		kInk);
	if (fAsking) {
		_DrawQuestion(bounds);
		return;
	}
	const char* help = B_TRANSLATE("Up and down choose, left and right "
		"change, Enter confirms");
	DrawText(this, help, BPoint(bounds.right - 32
		- Font(15, false).StringWidth(help), 48), Font(15, false), kInkSoft);

	int32 count = _CountLines();
	for (int32 line = 0; line < count; line++) {
		BRect frame = _LineFrame(line);
		if (frame.top < kHeader || frame.bottom > bounds.bottom)
			continue;

		bool current = line == fLine;
		FillRound(this, frame, 12, current
			? (rgb_color){ 255, 236, 179, 255 } : kWhite);
		if (current) {
			SetHighColor(kSun);
			SetPenSize(3);
			StrokeRoundRect(frame.InsetByCopy(1.5, 1.5), 12, 12);
			SetPenSize(1);
		}

		BPoint text(frame.left + 18, frame.top + 29);
		BString label;
		BString value;
		bool hidden = false;
		int32 game = line - 2;
		if (line == 0) {
			label = B_TRANSLATE("Play time per day");
			value = B_TRANSLATE("(%played% min used today)    ‹  %minutes% min  ›");
			BString number;
			number << (int32)fSettings.PlayedMinutes();
			value.ReplaceFirst("%played%", number.String());
			number.SetTo("");
			number << fSettings.DailyMinutes();
			value.ReplaceFirst("%minutes%", number.String());
		} else if (line == 1) {
			label = B_TRANSLATE("Loudest volume");
			value << "‹  " << fSettings.MaxVolume() << " %  ›";
		} else if (game < fLibrary.CountGames()) {
			const Game& entry = fLibrary.GameAt(game);
			label << entry.name << "  ·  " << entry.system;
			hidden = fSettings.IsHidden(entry);
			value = hidden ? B_TRANSLATE("hidden") : B_TRANSLATE("shown");
		} else if (game == fLibrary.CountGames()) {
			label = B_TRANSLATE("Back to the games");
		} else {
			label = B_TRANSLATE("Quit to the desktop");
		}

		DrawText(this, label.String(), text, Font(20, line < 2), kInk);
		if (!value.IsEmpty()) {
			BFont font = Font(20);
			DrawText(this, value.String(), BPoint(frame.right - 18
				- font.StringWidth(value.String()), text.y), font,
				hidden ? kInkSoft : kInk);
		}
	}
}


void
ParentsView::MouseDown(BPoint where)
{
	where = ToLayout(where);
	if (fAsking) {
		for (int32 i = 0; i < 3; i++) {
			if (_AnswerFrame(i).Contains(where))
				_Answer(i);
		}
		return;
	}
	for (int32 line = 0; line < _CountLines(); line++) {
		BRect frame = _LineFrame(line);
		if (frame.top < kHeader || !frame.Contains(where))
			continue;
		fLine = line;
		if (line < 2)
			_Change(line, where.x > frame.left + frame.Width() / 2 ? 1 : -1);
		else
			_Activate(line);
		Invalidate();
		return;
	}
}


void
ParentsView::HandleAction(Action action)
{
	if (fAsking) {
		if (action == kActionLeft && fChoice > 0)
			fChoice--;
		else if (action == kActionRight && fChoice < 2)
			fChoice++;
		else if (action == kActionConfirm)
			_Answer(fChoice);
		else if (action == kActionBack)
			Window()->PostMessage(kMsgCloseParents);
		Invalidate();
		return;
	}
	switch (action) {
		case kActionUp:
			if (fLine > 0)
				fLine--;
			break;
		case kActionDown:
			if (fLine < _CountLines() - 1)
				fLine++;
			break;
		case kActionLeft:
			_Change(fLine, -1);
			break;
		case kActionRight:
			_Change(fLine, 1);
			break;
		case kActionConfirm:
			_Activate(fLine);
			break;
		case kActionBack:
			Window()->PostMessage(kMsgCloseParents);
			break;
	}
	Invalidate();
}


void
ParentsView::_Change(int32 line, int32 direction)
{
	if (line == 0)
		fSettings.SetDailyMinutes(fSettings.DailyMinutes() + 5 * direction);
	else if (line == 1)
		fSettings.SetMaxVolume(fSettings.MaxVolume() + 10 * direction);
	else if (line - 2 < fLibrary.CountGames())
		_Activate(line);
	else
		return;
	Window()->PostMessage(kMsgSettingsChanged);
}


void
ParentsView::_Activate(int32 line)
{
	int32 game = line - 2;
	if (line < 2)
		return;
	if (game < fLibrary.CountGames()) {
		const Game& entry = fLibrary.GameAt(game);
		fSettings.SetHidden(entry, !fSettings.IsHidden(entry));
		Window()->PostMessage(kMsgSettingsChanged);
	} else if (game == fLibrary.CountGames())
		Window()->PostMessage(kMsgCloseParents);
	else
		Window()->PostMessage(kMsgExitApp);
}
