#pragma once
#include "UI/TownStyle.h"

class ATownHud;
class ATownPlayer;

// The base for anything that takes over the mouse and keyboard. Escape closes it.
class STownScreen : public SCompoundWidget
{
public:
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual TSharedRef<SWidget> FirstFocus() { return AsShared(); }

protected:
	void Close();
	ATownPlayer* Me() const;
	TWeakObjectPtr<ATownHud> Hud;
};
