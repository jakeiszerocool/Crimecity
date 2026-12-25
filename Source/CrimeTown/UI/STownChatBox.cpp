#include "UI/STownChatBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"

void STownChatBox::Construct(const FArguments& InArgs)
{
	OnSend = InArgs._OnSend;
	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(0.f, 0.f, 0.f, 120.f))
	[
		SNew(SBox)
		.WidthOverride(700.f)
		[
			SAssignNew(TextBox, SEditableTextBox)
			.HintText(FText::FromString(FString::Printf(TEXT("Say something to %s, then press Enter"), *InArgs._PersonName)))
			.OnTextCommitted(this, &STownChatBox::OnCommitted)
		]
	];
}

TSharedPtr<SWidget> STownChatBox::GetTextBox() const { return TextBox; }

void STownChatBox::OnCommitted(const FText& Text, ETextCommit::Type How)
{
	if (bDone) { return; } // closing the box can fire this a second time
	bDone = true;
	OnSend.ExecuteIfBound(How == ETextCommit::OnEnter ? Text.ToString() : FString());
}
