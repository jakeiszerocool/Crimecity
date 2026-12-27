#pragma once
#include "UI/STownScreen.h"

struct FTownOptions;
class ATownNpc;
class SEditableTextBox;
class SScrollBox;
class SVerticalBox;
class UTownTalkComponent;

// Facing one person, or one place. The town keeps moving behind it.
// With a person: who they are at the lower left, what is said along the bottom like subtitles, and what you can say and do on the right.
class STownFocus : public STownScreen
{
public:
	SLATE_BEGIN_ARGS(STownFocus) : _Person(nullptr) {}
		SLATE_ARGUMENT(ATownHud*, Hud)
		SLATE_ARGUMENT(ATownNpc*, Person) // null for a place
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~STownFocus() override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual TSharedRef<SWidget> FirstFocus() override;

private:
	TSharedRef<SWidget> PersonSide();
	TSharedRef<SWidget> PlaceSide();
	TSharedRef<SWidget> Fact(FString FTownOptions::* Value, const FLinearColor& Color, float Below); // one line about them, hidden while there's nothing to say
	TSharedRef<SWidget> TalkSide();
	TSharedRef<SWidget> Feeling(TCHAR Mark, const TCHAR* Name, int32 FTownOptions::* Value, const FLinearColor& Color, bool bFromMiddle);
	void OpenTyping(bool bOpen);
	void FillChoices();
	void AddLine(const FString& Speaker, const FString& Text, const FLinearColor& Color);
	void ReadTalk();
	void SayTyped(const FText& Text, ETextCommit::Type How);
	UTownTalkComponent* Talk() const;
	const FTownOptions& Options() const;

	TWeakObjectPtr<ATownNpc> Person;
	bool bPerson = false;
	bool bTalkChanged = true;
	bool bWasThinking = false;
	int32 SeenVersion = -1;
	bool bTalking = false;   // it did begin
	double NextTry = 0.0;
	TArray<FString> Shown;   // the lines already in the log
	int32 SeenFeed = 0;
	FString Mood;
	double ToEndUntil = 0.0;
	bool bTyping = false;    // the box for your own words is open
	FDelegateHandle Listening;
	TSharedPtr<SVerticalBox> Choices;
	TSharedPtr<SScrollBox> Log;
	TSharedPtr<SEditableTextBox> Typing;
	TSharedPtr<SWidget> FirstChoice;
};
