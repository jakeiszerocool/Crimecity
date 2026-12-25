#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
DECLARE_DELEGATE_OneParam(FOnTownChatSend, const FString&);

// One line of typing. Enter sends; Escape or clicking away closes.
class STownChatBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STownChatBox) {}
		SLATE_ARGUMENT(FString, PersonName)
		SLATE_EVENT(FOnTownChatSend, OnSend)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	TSharedPtr<SWidget> GetTextBox() const;

private:
	void OnCommitted(const FText& Text, ETextCommit::Type How);
	TSharedPtr<SEditableTextBox> TextBox;
	FOnTownChatSend OnSend;
	bool bDone = false;
};
