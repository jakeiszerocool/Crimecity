#include "UI/STownDisplay.h"
#include "CrimeTown.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NPC/TownNpc.h"
#include "Player/TownPlayer.h"
#include "Rendering/DrawElements.h"
#include "UI/TownHud.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/TownGameState.h"
#include "World/TownProps.h"

using namespace TownUi;

namespace
{
// The town behind can be as bright as snow, so nothing in the display goes without something dark under it.
TSharedRef<SWidget> OnPlate(const TSharedRef<SWidget>& Inside)
{
	return SNew(SBorder).BorderImage(Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f)).Padding(FMargin(12.f, 7.f, 12.f, 3.f)).HAlign(HAlign_Left) [ Inside ];
}

FLinearColor MoodColor(int32 Band) { return Band <= 0 ? Red() : Band == 1 ? Yellow() : Band == 2 ? White() : Bright(); }
}

void STownDisplay::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	SetCanTick(true);
	SetVisibility(EVisibility::HitTestInvisible);
	const auto ShowIf = [](auto Test) { return TAttribute<EVisibility>::CreateLambda([Test]() { return Test() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }); };
	const TSharedRef<SVerticalBox> Feelings = SNew(SVerticalBox);
	for (int32 Index = 0; Index < MostHurts; ++Index) { Feelings->AddSlot().AutoHeight() [ Hurt(Index) ]; }
	for (int32 Index = 0; Index < static_cast<int32>(Town::Feeling::Count); ++Index) { Feelings->AddSlot().AutoHeight() [ Need(Index) ]; }
	const TSharedRef<SVerticalBox> Wishlist = SNew(SVerticalBox);
	for (int32 Index = 0; Index < MostWishes; ++Index) { Wishlist->AddSlot().AutoHeight() [ Wish(Index) ]; }
	const auto Read = [](const FString& Text) { return TAttribute<FText>::CreateLambda([Source = &Text]() { return FText::FromString(*Source); }); };

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(Ink(0.82f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.Visibility(ShowIf([this]() { return bAsleep; }))
			[
				Label(TEXT("Asleep"), 44, White(), EFace::Black)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 22.f)
		[
			SNew(STownCompass).Hud(InArgs._Hud).Visibility(ShowIf([this]() { return bWalking && !bAsleep; }))
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(34.f, 28.f)
		[
			SNew(SBox).WidthOverride(430.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left) 
				[
					OnPlate(SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight() [ Label(Read(Clock), 18, FSlateColor(White()), EFace::Bold) ]
						+ SVerticalBox::Slot().AutoHeight() [ Label(Read(Weather), 13, FSlateColor(White())) ])
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SBorder).BorderImage(Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f)).Padding(FMargin(12.f, 6.f, 12.f, 3.f))
					.Visibility(ShowIf([this]() { return bWalking && !News.IsEmpty(); }))
					[
						SNew(STextBlock).Text(Read(News)).Font(Font(EFace::Regular, 13)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(SBorder).BorderImage(Plate(Ink(0.78f), Edge(), 6.f, 1.f)).Padding(FMargin(14.f, 12.f, 14.f, 9.f))
					.Visibility(ShowIf([this]() { return bWalking && !Notice.IsEmpty(); }))
					[
						SNew(STextBlock).Text(Read(Notice)).Font(Font(EFace::Regular, 14)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true)
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(34.f, 28.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right) [ OnPlate(Label(Read(Money), 18, FSlateColor(White()), EFace::Bold)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(SBorder).BorderImage(Plate(Hex(134, 40, 32), White(), 5.f, 1.5f)).Padding(FMargin(12.f, 7.f, 12.f, 4.f)).Visibility(ShowIf([this]() { return !Wanted.IsEmpty(); }))
				[
					Label(Read(Wanted), 13, FSlateColor(White()), EFace::Bold)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(SBorder).BorderImage(Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f)).Padding(FMargin(12.f, 8.f, 12.f, 2.f)).Visibility(ShowIf([this]() { return bWalking && !bAsleep && !Wishes[0].Text.IsEmpty(); }))
				[
					SNew(SBox).WidthOverride(300.f) [ Wishlist ]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(34.f, 34.f)
		[
			SNew(SBorder).BorderImage(Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f)).Padding(FMargin(12.f, 10.f)).Visibility(ShowIf([this]() { return bWalking; }))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
					[
						Label(Read(Mood), 14, TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(MoodColor(MoodBand)); }), EFace::Bold)
					]
					+ SVerticalBox::Slot().AutoHeight() [ Feelings ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 5.f)
				[
					SNew(STownBar).Width(260.f).Height(4.f).Value_Lambda([this]() { return Breath; }).Color(White())
					.Visibility(TAttribute<EVisibility>::CreateLambda([this]() { return Breath < 0.99f ? EVisibility::HitTestInvisible : EVisibility::Hidden; }))
				]
				+ SVerticalBox::Slot().AutoHeight() [ SNew(STownBar).Width(260.f).Height(10.f).Value_Lambda([this]() { return Health; }).Color_Lambda([this]() { return Health < 0.35f ? Red() : Bright(); }) ]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 90.f)
		[
			SNew(SVerticalBox).Visibility(ShowIf([this]() { return bWalking; }))
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 22.f)
			[
				SNew(SBox).MaxDesiredWidth(820.f)
				[
					SNew(STextBlock).Text(Read(Speech)).Font(Font(EFace::Regular, 17)).ColorAndOpacity(FSlateColor(White())).AutoWrapText(true).Justification(ETextJustify::Center)
					.ShadowOffset(FVector2D(1.0, 1.5)).ShadowColorAndOpacity(Ink(0.9f))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ Prompt(TEXT("E"), &STownDisplay::PromptE) ]
				+ SHorizontalBox::Slot().AutoWidth() [ Prompt(TEXT("Q"), &STownDisplay::PromptQ) ]
				+ SHorizontalBox::Slot().AutoWidth() [ Prompt(TEXT("F"), &STownDisplay::PromptF) ]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(34.f, 34.f)
		[
			SNew(SBorder).BorderImage(Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f)).Padding(FMargin(10.f, 8.f)).Visibility(ShowIf([this]() { return bWalking; }))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("Tab")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 18.f, 0.f) [ Label(TEXT("Menu"), 13, White()) ]
				+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("B")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 18.f, 0.f) [ Label(TEXT("Body"), 13, White()) ]
				+ SHorizontalBox::Slot().AutoWidth() [ Key(TEXT("M")) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 4.f, 0.f, 0.f) [ Label(TEXT("Map"), 13, White()) ]
			]
		]
	];
}

// An injury that can't wait. The rest is on the body page.
TSharedRef<SWidget> STownDisplay::Hurt(int32 Which)
{
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 6.f))
		.Visibility_Lambda([this, Which]() { return Hurts[Which].IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			Label(TAttribute<FText>::CreateLambda([this, Which]() { return FText::FromString(Hurts[Which]); }), 12,
				TAttribute<FSlateColor>::CreateLambda([this, Which]() { return FSlateColor(HurtStages[Which] >= 3 ? Red() : HurtStages[Which] == 2 ? Yellow() : White()); }), EFace::Bold)
		];
}

// A need stays out of sight until it starts to matter, and gets a stronger word as it grows.
TSharedRef<SWidget> STownDisplay::Need(int32 Which)
{
	const auto Stage = [this, Which]() { return Town::FeelingStage(Needs[Which]); };
	const auto Color = [Stage]() { return Stage() >= 3 ? Red() : Stage() == 2 ? Yellow() : White(); };
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 6.f))
		.Visibility_Lambda([Stage]() { return Stage() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(176.f)
				[
					Label(TAttribute<FText>::CreateLambda([Stage, Which]() { return FText::FromString(FString(UTF8_TO_TCHAR(Town::FeelingText(static_cast<Town::Feeling>(Which), Stage())))); }), 12,
						TAttribute<FSlateColor>::CreateLambda([Color]() { return FSlateColor(Color()); }), EFace::Bold)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STownBar).Width(84.f).Height(5.f).Value_Lambda([this, Which]() { return static_cast<float>(Needs[Which]) / 100.f; }).Color_Lambda(Color)
			]
		];
}

// Something you want right now. The dream comes last, in yellow.
TSharedRef<SWidget> STownDisplay::Wish(int32 Which)
{
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 6.f))
		.Visibility_Lambda([this, Which]() { return Wishes[Which].Text.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(EFace::Regular, 13)).AutoWrapText(true).Justification(ETextJustify::Right)
				.Text_Lambda([this, Which]() { return FText::FromString(Wishes[Which].Text); })
				.ColorAndOpacity_Lambda([this, Which]() { return FSlateColor(Wishes[Which].bDream ? Yellow() : White()); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STownBar).Width(110.f).Height(3.f).Value_Lambda([this, Which]() { return Wishes[Which].Done; })
				.Color_Lambda([this, Which]() { return Wishes[Which].bDream ? Yellow() : Bright(); })
				.Visibility(TAttribute<EVisibility>::CreateLambda([this, Which]() { return Wishes[Which].Done > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }))
			]
		];
}

TSharedRef<SWidget> STownDisplay::Prompt(const TCHAR* KeyName, FString STownDisplay::* Text)
{
	return SNew(SBorder).BorderImage(Plate(Ink(0.78f), Edge(), 6.f, 1.f)).Padding(FMargin(10.f, 8.f, 16.f, 8.f))
		.Visibility_Lambda([this, Text]() { return (this->*Text).IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth() [ Key(KeyName) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 4.f, 0.f, 0.f)
			[
				Label(TAttribute<FText>::CreateLambda([this, Text]() { return FText::FromString(this->*Text); }), 15, FSlateColor(White()), EFace::Bold)
			]
		];
}

const ATownPlayer* STownDisplay::Me() const { return Hud.IsValid() ? Hud->GetTownPlayer() : nullptr; }

void STownDisplay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (InCurrentTime < NextLook) { return; }
	NextLook = InCurrentTime + 0.1;
	Look();
}

void STownDisplay::Look()
{
	const ATownPlayer* Mine = Me();
	bWalking = Mine && !Hud->HasScreen();
	if (!Mine) { return; }
	const FTownSheet& Sheet = Mine->GetSheet();
	const FTownOptions& Options = Mine->GetOptions();
	const ATownGameState* State = Mine->GetWorld()->GetGameState<ATownGameState>();
	Clock = State ? HourText(State->TownHour).ToString() : FString();
	Weather = State ? ToUnreal(Town::WeatherText(State->TownHour)) : FString();
	News = State && !State->News.IsEmpty() ? TEXT("Word on the street: ") + State->News : FString();
	Money = FString::Printf(TEXT("$%d on you   $%d in the bank"), Mine->GetCarried(), Mine->GetStashed());
	Notice = Mine->GetNotice();
	Wanted = Sheet.Wanted > 0 ? FString::Printf(TEXT("WANTED, level %d of 3"), Sheet.Wanted) : FString();
	Health = static_cast<float>(Mine->GetHealth()) / static_cast<float>(FMath::Max(1, Mine->GetMaxHealth()));
	Breath = Mine->GetMaxBreath() > 0.f ? Mine->GetBreath() / Mine->GetMaxBreath() : 1.f; // nobody runs on a broken leg, so there is nothing to show
	// The worst first, because there is only room for a few.
	int32 Row = 0;
	for (int32 Stage = 4; Stage >= 1; --Stage)
	{
		for (int32 Index = 0; Index < FMath::Min(Sheet.Alarms.Num(), Sheet.AlarmStages.Num()) && Row < MostHurts; ++Index)
		{
			if (Sheet.AlarmStages[Index] == Stage) { Hurts[Row] = Sheet.Alarms[Index]; HurtStages[Row++] = Stage; }
		}
	}
	for (; Row < MostHurts; ++Row) { Hurts[Row].Empty(); }
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Needs)); ++Index) { Needs[Index] = Sheet.Feelings.IsValidIndex(Index) ? Sheet.Feelings[Index] : 0; }
	MoodBand = FMath::Clamp(Sheet.MoodBand, 0, static_cast<int32>(Town::MoodBand::Count) - 1);
	Mood = FString(TEXT("Mood: ")) + FString(UTF8_TO_TCHAR(Town::ToText(static_cast<Town::MoodBand>(MoodBand)))) + (Sheet.bSick ? TEXT(", and sick") : TEXT(""));
	for (int32 Index = 0; Index < MostWishes; ++Index)
	{
		Wishes[Index].Text = Sheet.Wants.IsValidIndex(Index) ? Sheet.Wants[Index] : FString();
		Wishes[Index].Done = Sheet.WantDone.IsValidIndex(Index) ? Sheet.WantDone[Index] : 0.f;
		Wishes[Index].bDream = Sheet.WantDreams.IsValidIndex(Index) && Sheet.WantDreams[Index];
	}
	bAsleep = Mine->IsAsleep();

	const ATownNpc* Near = bAsleep ? nullptr : Mine->FindNpc();
	const int32 Count = Options.CountIn(Town::ChoiceGroup::Place);
	FString Place = Options.Place;
	if (Count == 1)
	{
		// Only one thing to do, so the key does it right away.
		for (int32 Index = 0; Index < Options.Acts.Num(); ++Index) { if (Options.IsIn(Index, Town::ChoiceGroup::Place)) { Place = Options.Labels[Index]; } }
	}
	else if (Count == 0) { Place.Empty(); }
	PromptE = Near ? (Near->IsLying() ? TEXT("Check on ") : TEXT("Talk to ")) + Near->GetPersonName() : Place;
	PromptQ = Near ? Place : FString();
	const ATownLoot* Cash = Mine->FindLoot();
	PromptF = Cash ? FString::Printf(TEXT("Grab the $%d"), Cash->GetValue()) : FString();

	// What the closest talking person says, as a subtitle.
	Speech.Empty();
	double Closest = FMath::Square(1200.0);
	for (TActorIterator<ATownNpc> It(Mine->GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), Mine->GetActorLocation());
		if (It->GetLastLine().IsEmpty() || It->IsDown() || Distance > Closest) { continue; }
		Closest = Distance;
		Speech = It->GetPersonName() + TEXT(": ") + It->GetLastLine();
	}
}

void STownCompass::Construct(const FArguments& InArgs)
{
	Hud = InArgs._Hud;
	ForceVolatile(true);
	SetClipping(EWidgetClipping::ClipToBounds);
}

int32 STownCompass::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const ATownPlayer* Mine = Hud.IsValid() ? Hud->GetTownPlayer() : nullptr;
	if (!Mine) { return LayerId; }
	const float Wide = static_cast<float>(AllottedGeometry.GetLocalSize().X);
	constexpr float Span = 150.f; // degrees across the strip
	const float Facing = static_cast<float>(Mine->GetControlRotation().Yaw) + 90.f; // the game's X is east, and yaw turns clockwise
	const auto Place = [Wide, Facing](float Bearing) { return Wide * 0.5f + FMath::FindDeltaAngleDegrees(Facing, Bearing) / Span * Wide; };
	const auto Fade = [Wide](float X) { return FMath::Clamp((1.f - FMath::Abs(X / Wide * 2.f - 1.f)) * 4.f, 0.f, 1.f); };

	PaintBox(OutDrawElements, LayerId++, AllottedGeometry, FVector2f(0.f, 0.f), FVector2f(Wide, Hud->Waypoint.IsSet() ? 58.f : 40.f), FLinearColor::White, Plate(Ink(0.6f), Ink(0.f), 6.f, 0.f));
	PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(Wide * 0.12f, 26.f), FVector2f(Wide * 0.76f, 1.5f), White() * FLinearColor(1.f, 1.f, 1.f, 0.55f));
	static const TCHAR* const Names[] = {TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW")};
	for (int32 Step = 0; Step < 24; ++Step)
	{
		const float X = Place(static_cast<float>(Step) * 15.f);
		if (X < 0.f || X > Wide) { continue; }
		FLinearColor Color = White();
		Color.A = Fade(X);
		if (Step % 3 != 0) { PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2f(X - 0.75f, 20.f), FVector2f(1.5f, 6.f), Color); continue; }
		const FString Name = Names[Step / 3];
		const FSlateFontInfo Face = Font(Step % 6 == 0 ? EFace::Black : EFace::Regular, Step % 6 == 0 ? 15 : 11);
		PaintText(OutDrawElements, LayerId, AllottedGeometry, FVector2f(X - TextWidth(Name, Face) * 0.5f, Step % 6 == 0 ? 1.f : 6.f), Name, Face, Color);
	}

	TArray<FTownPlace> Shown;
	for (const FTownPlace& Known : Hud->Places()) { if (Known.bYours) { Shown.Add(Known); } }
	const FVector From = ATownHud::MapSpotOf(Mine);
	const auto Pin = [&](const FTownPlace& To, const FLinearColor& Color, bool bDistance)
	{
		const FVector2D Way = To.At - FVector2D(From.X, From.Y);
		const float X = FMath::Clamp(Place(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))) + 90.f), 14.f, Wide - 14.f);
		PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(X - 9.f, 18.f), FVector2f(18.f, 18.f), FLinearColor::White, Plate(Color, Ink(), 9.f, 1.5f));
		const FSlateFontInfo Face = Font(EFace::Black, 9);
		PaintText(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(X - TextWidth(To.Letter, Face) * 0.5f, 21.f), To.Letter, Face, Ink());
		if (!bDistance) { return; }
		const FString Far = FString::Printf(TEXT("%d m"), static_cast<int32>(Way.Size() / 100.0));
		const FSlateFontInfo Small = Font(EFace::Bold, 11);
		const float Width = TextWidth(Far, Small);
		PaintText(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(FMath::Clamp(X - Width * 0.5f, 0.f, Wide - Width), 40.f), Far, Small, Color);
	};
	for (const FTownPlace& Known : Shown) { Pin(Known, White(), false); }
	if (Hud->Waypoint.IsSet()) { Pin(Hud->Waypoint.GetValue(), Yellow(), true); }
	return LayerId + 2;
}
