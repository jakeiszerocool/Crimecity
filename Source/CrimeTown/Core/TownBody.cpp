// How a body takes a hit, layer by layer, and how it mends. The reasons and sources behind the numbers are in docs/BODY.md.
#include "TownBody.h"
#include "TownDice.h"
#include <algorithm>
#include <cmath>

namespace Town
{
namespace
{
// What lies where. Force is spent on the way in: muscle soaks it up, bone stops it or breaks, and the rest reaches the organs.
struct BodyFacts
{
	const char* Name;
	float Muscle;   // force it can soak up
	float Bone;     // force that breaks it in one blow. 0 is no bone in front
	int Cover;      // percent chance that a blade or a bullet meets bone
	float Shakes;   // how much of a blow goes through a bone that holds
	int Bleeds;     // milliliters an hour when it's wide open
	float Hurts;
	int Weeks;      // for a clean break to knit in real life. One week is half a day in the game
	int Share;      // of blows that land here
	bool bSplint;   // can be splinted
};
const BodyFacts& FactsOf(BodyPart What)
{
	static const BodyFacts List[] = {
		{"head", 4.f, 75.f, 90, 0.3f, 500, 1.2f, 6, 18, false}, {"neck", 12.f, 60.f, 25, 0.25f, 1500, 1.1f, 8, 3, false}, {"chest", 14.f, 45.f, 55, 0.15f, 600, 1.f, 6, 27, false}, {"belly", 22.f, 0.f, 0, 1.f, 700, 1.f, 6, 16, false},
		{"left arm", 14.f, 48.f, 40, 0.f, 700, 0.9f, 8, 9, true}, {"right arm", 14.f, 48.f, 40, 0.f, 700, 0.9f, 8, 9, true}, {"left hand", 4.f, 28.f, 60, 0.f, 200, 0.8f, 5, 2, true}, {"right hand", 4.f, 28.f, 60, 0.f, 200, 0.8f, 5, 2, true},
		{"left leg", 26.f, 80.f, 35, 0.f, 1100, 1.f, 11, 6, true}, {"right leg", 26.f, 80.f, 35, 0.f, 1100, 1.f, 11, 6, true}, {"left foot", 5.f, 38.f, 70, 0.f, 200, 0.8f, 6, 1, true}, {"right foot", 5.f, 38.f, 70, 0.f, 200, 0.8f, 6, 1, true}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(PartCount), "one row for every body part");
	return List[static_cast<int>(What)];
}
struct OrganFacts { const char* Name; float Inside; }; // Inside: milliliters an hour for each percent it's hurt
const OrganFacts& FactsOf(Organ What)
{
	static const OrganFacts List[] = {{"brain", 0.f}, {"windpipe", 2.f}, {"spine", 0.f}, {"heart", 30.f}, {"left lung", 3.f}, {"right lung", 3.f}, {"liver", 7.f}, {"spleen", 9.f}, {"kidneys", 4.f}, {"gut", 1.5f}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(OrganCount), "one row for every organ");
	return List[static_cast<int>(What)];
}
struct OrganOdds { Organ Which; int Weight; };
const std::vector<OrganOdds>& Behind(BodyPart Where)
{
	static const std::vector<OrganOdds> Head = {{Organ::Brain, 1}}, Neck = {{Organ::Throat, 6}, {Organ::Spine, 4}}, Chest = {{Organ::Heart, 2}, {Organ::LeftLung, 4}, {Organ::RightLung, 4}},
		Belly = {{Organ::Liver, 5}, {Organ::Spleen, 3}, {Organ::Kidneys, 3}, {Organ::Gut, 8}, {Organ::Spine, 1}}, Nothing;
	return Where == BodyPart::Head ? Head : Where == BodyPart::Neck ? Neck : Where == BodyPart::Chest ? Chest : Where == BodyPart::Belly ? Belly : Nothing;
}

constexpr float Percent1 = 100.f;    // one percent of Ruined
constexpr int NeedsKnife = 4000;     // an organ hurt this badly doesn't mend without surgery
constexpr int KnockedOut = 3000;     // to the brain
constexpr int HoursPerWeek = 12;     // of real healing
constexpr int BandageHours = 24;     // before it's dirty
constexpr int SafeDirt = 25;         // a body deals with this much by itself
constexpr float DropsAt = 0.2f;      // of all the room they had
constexpr int MostScar = 6000;
constexpr int MostBleeding = 900;    // milliliters an hour. Time to do something about it, but not much

int Kept(float Value) { return std::max(0, std::min(Ruined, static_cast<int>(Value + 0.5f))); }
void Add(int& To, float Amount) { To = Kept(static_cast<float>(To) + Amount); }
float Share(int Value) { return static_cast<float>(Value) / static_cast<float>(Ruined); }
bool IsOpen(const PartState& Of) { return Of.Skin > 300 || Of.Burn > 2500 || Of.Lodged; }
float BrainRoom(const Body& Of) { return 1.f - static_cast<float>(Of.At(Organ::Brain)) / static_cast<float>(KnockedOut); }
float BloodRoom(const Body& Of) { return 1.f - static_cast<float>(FullBlood - Of.Blood) / static_cast<float>(FullBlood - FaintBlood); }
float WeakRoom(const Body& Of) { return 1.f - Share(Of.Weak); }
float LungRoom(const Body& Of) { return 1.f - 0.5f * (Share(Of.At(Organ::LeftLung)) + Share(Of.At(Organ::RightLung))); }

// How far somebody is from dropping. Every danger takes its share, so several small ones do it as surely as a big one.
float RoomLeft(const Body& Of, float Grit, int Hour)
{
	const float PainRoom = 1.f - static_cast<float>(PainOf(Of, Hour)) / (100.f - 25.f / Grit);
	const float Rooms[] = {PainRoom, BrainRoom(Of), BloodRoom(Of), WeakRoom(Of), 1.f - Share(Of.Shaken), LungRoom(Of), 1.f - Share(Of.At(Organ::Heart)), 1.f - Share(Of.At(Organ::Throat))};
	float Left = 1.f;
	for (float Room : Rooms) { if (Room <= 0.f) { return 0.f; } Left *= std::min(1.f, Room); }
	return std::max(0.f, (Left - DropsAt) / (1.f - DropsAt));
}

// What a broken bone, a torn muscle and old damage take away from one limb.
float LossOf(const PartState& Of)
{
	const float Bone = Of.Bone >= Broken ? (Of.Cast ? 0.35f : Of.Splint ? 0.5f : 0.85f) : Of.Bone >= Cracked ? (Of.Cast ? 0.15f : Of.Splint ? 0.2f : 0.35f) : 0.f;
	return std::min(0.95f, Bone + 0.35f * Share(Of.Muscle) + 0.2f * Share(Of.Skin) + 0.35f * Share(Of.Burn) + 0.2f * Share(Of.Germs) + Share(Of.Scar));
}
float BoneNeeds(BodyPart Where, float Grit, const PartState& Of) { return FactsOf(Where).Bone * (0.5f + 0.5f * Grit) * (1.f - 0.5f * Share(Of.Bone)); } // a cracked bone breaks more easily

// Force that reached the bone. True if this is what broke it.
bool StrikeBone(PartState& Of, HitReport& Out, float Force, float Needs, float Factor)
{
	if (Needs <= 0.f) { return false; }
	const float Ratio = Force / Needs;
	if (Ratio < 0.4f) { return false; } // bones bend a little
	const int Before = Of.Bone;
	Add(Of.Bone, static_cast<float>(Broken) * Ratio * Ratio * Factor);
	Out.Bone += Of.Bone - Before;
	if (Before < Broken && Of.Bone >= Broken) { Of.Splint = Of.Cast = 0; return true; }
	return false;
}
void Reach(Body& Of, HitReport& Out, BodyPart Where, float Force, unsigned Dice)
{
	const std::vector<OrganOdds>& Here = Behind(Where);
	if (Here.empty() || Force <= 0.f) { return; }
	int Total = 0;
	for (const OrganOdds& Next : Here) { Total += Next.Weight; }
	int Pick = static_cast<int>(Luck::Scramble(static_cast<int>(Dice), 0, 1) % static_cast<unsigned>(Total));
	for (const OrganOdds& Next : Here)
	{
		if (Pick >= Next.Weight) { Pick -= Next.Weight; continue; }
		const int Before = Of.At(Next.Which);
		Add(Of.At(Next.Which), Force * Percent1);
		const int Harm = Of.At(Next.Which) - Before;
		Out.Inner += Harm;
		Out.Reached = Next.Which;
		// A bruised organ holds. A torn one bleeds where nobody can see it.
		if (Harm >= 1000) { Of.Inside += static_cast<int>(FactsOf(Next.Which).Inside * static_cast<float>(Harm) / Percent1); }
		return;
	}
}
}

std::vector<int*> BodyNumbers(Body& Of)
{
	std::vector<int*> Out = {&Of.Blood, &Of.Inside, &Of.Weak, &Of.Shaken, &Of.OutUntil, &Of.NumbUntil, &Of.CureUntil};
	for (int& Value : Of.Organs) { Out.push_back(&Value); }
	for (PartState& Next : Of.Parts)
	{
		for (int* Value : {&Next.Skin, &Next.Muscle, &Next.Bone, &Next.Burn, &Next.Bleeding, &Next.Dirt, &Next.Germs, &Next.Lodged, &Next.Dressed, &Next.Stitched, &Next.Splint, &Next.Cast, &Next.Scar, &Next.Last}) { Out.push_back(Value); }
	}
	return Out;
}

HitReport HurtBody(Body& Of, const Hit& What, float Grit, int Hour, unsigned Dice)
{
	HitReport Out;
	if (!(What.Force > 0.f)) { return Out; }
	PartState& Part = Of.At(What.Where);
	const BodyFacts& Facts = FactsOf(What.Where);
	const auto Chance = [Dice](unsigned Salt, int Percent) { return static_cast<int>(Luck::Scramble(static_cast<int>(Dice), 0, Salt) % 100u) < Percent; };
	const float Needs = BoneNeeds(What.Where, Grit, Part);
	const PartState Before = Part;
	float Left = What.Force, Bleeds = 1.f;
	bool bArtery = false;
	const auto Soak = [&](float Most, float PerPoint)
	{
		const float Took = std::min(Left, Most * Grit);
		Add(Part.Muscle, Took * PerPoint * Percent1);
		Left -= Took;
	};
	switch (What.Kind)
	{
	case HitKind::Blunt:
	{
		// Skin splits where bone sits right under it. Everything else is a bruise first.
		const float Splits = Facts.Muscle <= 5.f ? 45.f : 90.f;
		if (Left > Splits) { Add(Part.Skin, (Left - Splits) * 0.8f * Percent1); }
		Bleeds = 0.4f;
		Soak(Facts.Muscle, 0.8f);
		Out.bBroke = StrikeBone(Part, Out, Left, Needs, 1.f);
		const float Through = Facts.Bone <= 0.f ? Left : Left * Facts.Shakes + (Out.bBroke ? std::max(0.f, Left - Needs) * 0.7f : 0.f);
		Reach(Of, Out, What.Where, Through / Grit, Dice);
		break;
	}
	case HitKind::Cut:
		Add(Part.Skin, Left * 1.2f * Percent1);
		Left = std::max(0.f, Left - 6.f);
		Soak(Facts.Muscle, 1.4f);
		Out.bBroke = StrikeBone(Part, Out, Left, Needs, 0.6f);
		if (Facts.Bone <= 0.f || Out.bBroke || !Chance(2, 50 + Facts.Cover / 2)) { Reach(Of, Out, What.Where, Left, Dice); }
		bArtery = Chance(3, 6);
		break;
	case HitKind::Stab:
		Add(Part.Skin, (12.f + 0.3f * Left) * Percent1);
		Bleeds = 1.2f;
		Left = std::max(0.f, Left - 3.f);
		Soak(0.4f * Facts.Muscle, 1.2f);
		if (Chance(2, Facts.Cover)) { Out.bBroke = StrikeBone(Part, Out, 0.6f * Left, Needs, 1.f); Left -= 0.6f * Facts.Bone; } // the blade meets bone and loses most of its force
		Reach(Of, Out, What.Where, 1.4f * Left, Dice);
		bArtery = Chance(3, 12);
		break;
	case HitKind::Bullet:
		Add(Part.Skin, 25.f * Percent1);
		Bleeds = 1.4f;
		Soak(0.8f * Facts.Muscle, 2.f);
		if (Chance(2, Facts.Cover)) { Out.bBroke = StrikeBone(Part, Out, Left, Needs, 1.5f); Left -= 0.5f * Facts.Bone; }
		Reach(Of, Out, What.Where, Left, Dice);
		if (Left < 0.75f * What.Force) { Part.Lodged = 1; Out.bLodged = true; }
		else { Add(Part.Skin, 25.f * Percent1); } // out the other side
		bArtery = Chance(3, 15);
		break;
	case HitKind::Bite:
		Add(Part.Skin, Left * 0.8f * Percent1);
		Bleeds = 0.8f;
		Soak(Facts.Muscle, 0.8f);
		Out.bBroke = StrikeBone(Part, Out, 0.6f * Left, Needs, 1.f);
		break;
	case HitKind::Burn: case HitKind::Frost:
		Add(Part.Burn, Left * (What.Kind == HitKind::Burn ? 1.2f : 1.f) * Percent1);
		if (Left > 45.f) { Add(Part.Muscle, (Left - 45.f) * 0.8f * Percent1); } // down to the muscle
		break;
	default: break;
	}
	if (What.Kind <= HitKind::Bite) { Add(Of.Shaken, What.Force * (Facts.bSplint ? 0.12f : 0.3f) * (What.Kind == HitKind::Blunt ? 1.f : 0.5f) * Percent1 / Grit); }
	// A broken rib has to go somewhere, and a shattered limb comes through the skin.
	if (Out.bBroke && What.Where == BodyPart::Chest && What.Kind != HitKind::Bullet && Chance(4, 50))
	{
		const Organ Lung = Chance(5, 50) ? Organ::LeftLung : Organ::RightLung;
		Add(Of.At(Lung), 15.f * Percent1);
		Of.Inside += 40;
		Out.Inner += static_cast<int>(15.f * Percent1);
		Out.Reached = Lung;
	}
	if (Facts.bSplint && Before.Bone < Shattered && Part.Bone >= Shattered) { Add(Part.Skin, 20.f * Percent1); }

	Out.Skin = Part.Skin - Before.Skin;
	Out.Muscle = Part.Muscle - Before.Muscle;
	Out.Burn = Part.Burn - Before.Burn;
	if (Out.Skin > 0)
	{
		const bool bBig = bArtery && What.Where != BodyPart::Head && Facts.Bleeds >= 700;
		Part.Bleeding = std::min(4000, Part.Bleeding + static_cast<int>(static_cast<float>(Facts.Bleeds) * Share(Out.Skin) * Bleeds * (bBig ? 3.f : 1.f)));
		Part.Dressed = Part.Stitched = 0; // whatever was on it is soaked or torn
	}
	if (Out.Skin > 0 || Out.Burn > 0)
	{
		Part.Dirt = std::max(Part.Dirt, std::max(0, std::min(100, What.Dirt)));
		Part.Last = static_cast<int>(What.Kind);
	}
	if (Out.bLodged) { Part.Dirt = std::max(Part.Dirt, 45); }

	Out.bDead = IsDead(Of);
	Out.bOut = !Out.bDead && RoomLeft(Of, Grit, Hour) <= 0.f;
	if (Out.bOut) { Of.OutUntil = std::max(Of.OutUntil, Hour + 1 + Of.At(Organ::Brain) / 2500); }

	// The worst of it, in words.
	const auto Join = [&Out](const std::string& Text) { if (!Text.empty()) { Out.Text += (Out.Text.empty() ? "" : " and ") + Text; } };
	if (Out.bBroke || (Before.Bone < Cracked && Part.Bone >= Cracked)) { Join(BoneText(What.Where, Part.Bone)); }
	if (Out.Inner >= 1000 && Out.Reached != Organ::Count) { Join(Out.Reached == Organ::Brain ? "a concussion" : std::string("a hurt ") + ToText(Out.Reached)); }
	if (Out.Burn >= 1000) { Join((What.Kind == HitKind::Frost ? "frostbite on the " : Out.Burn >= 4000 ? "a bad burn on the " : "a burn on the ") + std::string(Facts.Name)); }
	if (Out.Skin >= 800)
	{
		const char* const Kinds[] = {"a split in the skin of the ", Out.Skin >= Gaping ? "a deep cut to the " : "a cut on the ", "a stab wound to the ", "a bullet wound to the ", "a bite on the "};
		if (What.Kind <= HitKind::Bite) { Join(std::string(Kinds[static_cast<int>(What.Kind)]) + Facts.Name); }
	}
	return Out;
}

BodyPart PartAt(float Height, float Side)
{
	const bool bRight = Side > 0.f;
	const float Off = std::fabs(Side);
	if (Height >= 0.88f) { return BodyPart::Head; }
	if (Height >= 0.83f) { return Off < 0.35f ? BodyPart::Neck : bRight ? BodyPart::RightArm : BodyPart::LeftArm; }
	if (Off >= 0.6f && Height >= 0.52f) { return bRight ? BodyPart::RightArm : BodyPart::LeftArm; }
	if (Off >= 0.6f && Height >= 0.42f) { return bRight ? BodyPart::RightHand : BodyPart::LeftHand; }
	if (Height >= 0.66f) { return BodyPart::Chest; }
	if (Height >= 0.5f) { return BodyPart::Belly; }
	if (Height >= 0.06f) { return bRight ? BodyPart::RightLeg : BodyPart::LeftLeg; }
	return bRight ? BodyPart::RightFoot : BodyPart::LeftFoot;
}

BodyPart PartByChance(float Roll)
{
	float Left = Roll * 100.f; // Share adds up to 100
	for (int Index = 0; Index < PartCount; ++Index)
	{
		Left -= static_cast<float>(FactsOf(static_cast<BodyPart>(Index)).Share);
		if (Left < 0.f) { return static_cast<BodyPart>(Index); }
	}
	return BodyPart::Chest;
}

// How it holds up

int PainOf(const Body& Of, int Hour)
{
	float Calm = 1.f; // what's left of not hurting
	for (int Index = 0; Index < PartCount; ++Index)
	{
		const PartState& Part = Of.Parts[Index];
		const float Held = Part.Cast ? 0.25f : Part.Splint ? 0.4f : 1.f;
		const float Bone = Share(Part.Bone) * (Part.Bone >= Cracked ? 0.5f * Held : 0.2f);
		const float Hurts = (0.35f * Share(Part.Skin) + 0.45f * Share(Part.Muscle) + Bone + 0.6f * Share(Part.Burn) + 0.35f * Share(Part.Germs)) * FactsOf(static_cast<BodyPart>(Index)).Hurts;
		Calm *= 1.f - std::min(0.9f, Hurts);
	}
	for (int Index = 0; Index < OrganCount; ++Index) { if (Index != static_cast<int>(Organ::Brain)) { Calm *= 1.f - 0.4f * Share(Of.Organs[Index]); } }
	return static_cast<int>(100.f * (1.f - Calm) * (Hour < Of.NumbUntil ? 0.45f : 1.f) + 0.5f);
}

bool IsDead(const Body& Of)
{
	return Of.Blood <= DeadBlood || Of.At(Organ::Brain) >= Ruined || Of.At(Organ::Heart) >= Ruined || Of.At(Organ::Throat) >= Ruined || (Of.At(Organ::LeftLung) >= Ruined && Of.At(Organ::RightLung) >= Ruined) || Of.Weak >= Ruined;
}

bool IsHurt(const Body& Of)
{
	if (Of.Blood < FullBlood || Of.Inside > 0 || Of.Weak > 0 || Of.Shaken > 0 || Of.OutUntil > 0) { return true; }
	for (int Harm : Of.Organs) { if (Harm > 0) { return true; } }
	for (const PartState& Next : Of.Parts) { if (Next.Skin || Next.Muscle || Next.Bone || Next.Burn || Next.Bleeding || Next.Germs || Next.Lodged || Next.Scar) { return true; } }
	return false;
}

int BleedingOf(const Body& Of)
{
	int Total = Of.Inside;
	for (const PartState& Next : Of.Parts) { Total += Next.Bleeding; }
	return std::min(MostBleeding, Total);
}

float LifeLeft(const Body& Of, float Grit, int Hour) { return IsDead(Of) || Hour < Of.OutUntil ? 0.f : std::max(0.03f, RoomLeft(Of, Grit, Hour)); }

float Walking(const Body& Of)
{
	const float Left = 1.f - std::max(LossOf(Of.At(BodyPart::LeftLeg)), LossOf(Of.At(BodyPart::LeftFoot)));
	const float Right = 1.f - std::max(LossOf(Of.At(BodyPart::RightLeg)), LossOf(Of.At(BodyPart::RightFoot)));
	const float Legs = 0.65f * std::min(Left, Right) + 0.35f * std::max(Left, Right); // one bad leg is what makes you limp
	const float Faint = Of.Blood >= FullBlood * 85 / 100 ? 1.f : 0.5f + 0.5f * std::max(0.f, static_cast<float>(Of.Blood - DeadBlood) / 1750.f);
	return std::max(0.2f, Legs * (1.f - 0.9f * Share(Of.At(Organ::Spine))) * Faint);
}
float Handiness(const Body& Of)
{
	const float Left = 1.f - std::max(LossOf(Of.At(BodyPart::LeftArm)), LossOf(Of.At(BodyPart::LeftHand)));
	const float Right = 1.f - std::max(LossOf(Of.At(BodyPart::RightArm)), LossOf(Of.At(BodyPart::RightHand)));
	return std::max(0.15f, 0.5f * (Left + Right));
}
float Breathing(const Body& Of)
{
	const float Blood = std::min(1.f, 0.4f + 0.6f * static_cast<float>(Of.Blood - DeadBlood) / 2000.f);
	return std::max(0.1f, LungRoom(Of) * (Of.At(BodyPart::Chest).Bone >= Cracked ? 0.6f : 1.f) * Blood * (1.f - 0.5f * Share(Of.At(Organ::Heart))));
}
float Clearness(const Body& Of) { return std::max(0.4f, 1.f - 1.5f * Share(Of.At(Organ::Brain))); }

// Treatment

bool NeedsBandage(const PartState& Of) { return (Of.Skin > 300 || Of.Burn > 1000) && (Of.Dressed == 0 || Of.Dressed > BandageHours); }
bool NeedsCleaning(const PartState& Of) { return (Of.Skin > 300 || Of.Burn > 1000) && Of.Dirt > SafeDirt; }
bool NeedsStitches(const PartState& Of) { return Of.Skin >= Gaping && Of.Stitched == 0; }
bool NeedsSplint(const PartState& Of, BodyPart Where) { return FactsOf(Where).bSplint && Of.Bone >= Cracked && Of.Splint == 0 && !Of.Cast; }
bool NeedsCast(const PartState& Of) { return Of.Bone >= Cracked && Of.Bone < Shattered && !Of.Cast; }
bool NeedsSurgery(const Body& Of)
{
	if (Of.Inside >= 60) { return true; }
	for (int Index = 0; Index < OrganCount; ++Index) { if (Index != static_cast<int>(Organ::Brain) && Of.Organs[Index] >= NeedsKnife) { return true; } }
	for (const PartState& Next : Of.Parts) { if (Next.Lodged || (Next.Bone >= Shattered && !Next.Cast)) { return true; } }
	return false;
}

void PutBandage(PartState& Of, bool bClean)
{
	Of.Bleeding = Of.Bleeding < 250 ? 0 : Of.Bleeding / 4;
	Of.Dressed = bClean ? 1 : 1 + BandageHours / 2; // a shirt doesn't stay clean for long
	if (!bClean) { Of.Dirt = std::min(100, Of.Dirt + 10); }
}
void CleanWound(PartState& Of, bool bProperly) { Of.Dirt = std::min(Of.Dirt, bProperly ? 5 : 20); }
void SewWound(PartState& Of, float Quality)
{
	Of.Bleeding = 0;
	Of.Stitched = std::max(1, std::min(100, static_cast<int>(100.f * Quality)));
}
void SplintBone(PartState& Of, float Quality) { Of.Splint = std::max(1, std::min(100, static_cast<int>(100.f * Quality))); }

void Operate(Body& Of)
{
	Of.Inside = 0;
	for (int Index = 0; Index < OrganCount; ++Index) { if (Index != static_cast<int>(Organ::Brain)) { Of.Organs[Index] = std::min(Of.Organs[Index], NeedsKnife - 1000); } }
	for (PartState& Next : Of.Parts)
	{
		Next.Lodged = 0;
		if (Next.Bone >= Shattered) { Next.Bone = Broken + 1000; Next.Cast = 1; Next.Splint = 100; } // plates and screws
	}
}

void TreatAll(Body& Of, int Hour)
{
	for (int Index = 0; Index < PartCount; ++Index)
	{
		PartState& Next = Of.Parts[Index];
		Next.Bleeding = 0;
		if (Next.Skin > 0 || Next.Burn > 0) { CleanWound(Next, true); PutBandage(Next, true); }
		if (NeedsStitches(Next)) { SewWound(Next, 1.f); }
		if (NeedsCast(Next)) { Next.Cast = 1; Next.Splint = 100; }
		if (Next.Bone >= Shattered && !Next.Cast) { Next.Splint = std::max(Next.Splint, 60); } // held still until surgery
		if (Next.Germs >= Infected / 2) { Of.CureUntil = std::max(Of.CureUntil, Hour + 48); }
	}
	Of.NumbUntil = std::max(Of.NumbUntil, Hour + 12);
}

void Stabilize(Body& Of, float Grit)
{
	Of.OutUntil = Of.Shaken = 0;
	Of.Blood = std::max(Of.Blood, FullBlood * 85 / 100);
	Of.Weak = std::min(Of.Weak, 2000);
	Of.At(Organ::Brain) = std::min(Of.At(Organ::Brain), 1500);
	// It has to hold when the painkillers wear off, or they would be back within the hour.
	for (int Try = 0; Try < 40 && RoomLeft(Of, Grit, Of.NumbUntil) < 0.2f; ++Try)
	{
		for (int& Harm : Of.Organs) { Harm = Harm * 85 / 100; }
		for (PartState& Next : Of.Parts) { Next.Skin = Next.Skin * 85 / 100; Next.Muscle = Next.Muscle * 85 / 100; Next.Burn = Next.Burn * 85 / 100; Next.Germs = Next.Germs * 85 / 100; Next.Bone = Next.Bone > Broken ? std::max(Broken, Next.Bone * 85 / 100) : Next.Bone; }
	}
}

int StiffnessOf(const Body& Of)
{
	int Total = 0;
	for (const PartState& Next : Of.Parts) { Total += Next.Scar; }
	return Total;
}

// Every hour

void HealBody(Body& Of, const Upkeep& How, std::vector<std::string>& News)
{
	const auto Fades = [](int& Value, float Amount) { Value = Kept(static_cast<float>(Value) - Amount); };
	const bool bCured = How.Hour < Of.CureUntil;
	bool bSick = false;
	const int Lost = BleedingOf(Of);
	for (int Index = 0; Index < PartCount; ++Index)
	{
		const BodyPart Where = static_cast<BodyPart>(Index);
		const BodyFacts& Facts = FactsOf(Where);
		PartState& Part = Of.Parts[Index];
		const std::string Name = std::string("Your ") + Facts.Name;

		// Bleeding. Small cuts clot, big ones don't.
		if (Part.Bleeding < 600) { Part.Bleeding = Part.Bleeding * (Part.Bleeding < 200 ? 60 : 85) / 100; }
		if (Part.Bleeding < 10) { Part.Bleeding = 0; }

		// Dirt gets into an open wound, and into an old bandage. Germs grow on it.
		const bool bOpen = IsOpen(Part);
		if (Part.Dressed) { ++Part.Dressed; }
		if (bOpen && Part.Dirt < 60 && (!Part.Dressed || Part.Dressed > BandageHours)) { ++Part.Dirt; }
		const int Before = Part.Germs;
		float Grow = bOpen && Part.Dirt > SafeDirt ? 6.f * static_cast<float>(Part.Dirt - SafeDirt) : -200.f;
		if (Part.Germs >= Infected) { Grow = std::max(Grow, 60.f); } // past this point washing it isn't enough
		if (bCured) { Grow = -500.f; }
		Add(Part.Germs, Grow);
		if (Before < Infected && Part.Germs >= Infected) { News.push_back(Name + (Index >= static_cast<int>(BodyPart::LeftArm) ? " is hot, red and swollen." : " wound is hot, red and swollen.") + " It's infected, and only a doctor's pills will clear it up."); }
		if (Part.Germs >= Infected) { bSick = true; Add(Of.Weak, 30.f + static_cast<float>(Part.Germs - Infected) / 25.f); }

		// Skin and burns. Deep wounds only close when something holds them shut.
		const bool bWasOpen = Part.Skin > 0 || Part.Burn > 0;
		const float Slow = Part.Germs >= Infected ? 0.2f : 1.f;
		if (Part.Skin > 0 && !Part.Bleeding && !(Part.Lodged && Part.Skin <= 1000))
		{
			const float Rate = Part.Stitched ? 180.f : Part.Skin >= Gaping ? (Part.Dressed ? 30.f : 0.f) : Part.Dressed ? 90.f : 50.f;
			const int Was = Part.Skin;
			Fades(Part.Skin, Rate * How.Rate * Slow);
			if (Was >= Gaping || Part.Stitched) { Part.Scar = std::min(MostScar, Part.Scar + static_cast<int>(static_cast<float>(Was - Part.Skin) * 0.15f * (1.f - static_cast<float>(Part.Stitched) / 100.f))); }
		}
		if (Part.Burn > 0)
		{
			const int Was = Part.Burn;
			Fades(Part.Burn, (Part.Dressed ? 100.f : 50.f) * How.Rate * Slow);
			if (Was >= Broken) { Part.Scar = std::min(MostScar, Part.Scar + static_cast<int>(static_cast<float>(Was - Part.Burn) * 0.15f)); }
		}
		if (bWasOpen && Part.Skin == 0 && Part.Burn == 0)
		{
			Part.Dressed = Part.Stitched = Part.Dirt = 0;
			if (!Part.Lodged) { News.push_back(std::string("The wound on your ") + Facts.Name + " has closed."); }
		}
		Fades(Part.Muscle, 200.f * How.Rate * Slow);

		// Bone. Left alone it takes three times as long and grows back crooked.
		if (Part.Bone > 0)
		{
			const bool bCrack = Part.Bone >= Cracked, bHeld = Part.Cast || Part.Splint || !Facts.bSplint;
			const float Hold = !bCrack ? 1.f : Part.Cast ? 1.f : Part.Splint ? 0.9f : !Facts.bSplint ? 0.7f : Part.Bone >= Broken ? 0.3f : 0.6f;
			const int Was = Part.Bone;
			Fades(Part.Bone, static_cast<float>(Broken) / static_cast<float>(Facts.Weeks * HoursPerWeek) * How.Rate * Hold * Slow);
			const float Crooked = !bCrack || Part.Cast || !Facts.bSplint ? 0.f : bHeld ? std::max(0.f, 0.4f * (0.75f - static_cast<float>(Part.Splint) / 100.f)) : 0.4f;
			Part.Scar = std::min(MostScar, Part.Scar + static_cast<int>(static_cast<float>(Was - Part.Bone) * Crooked));
			if (Part.Bone == 0 && (Part.Cast || Part.Splint))
			{
				News.push_back(Facts.bSplint ? Name + " is whole again. The " + (Part.Cast ? "cast" : "splint") + " comes off." : Name + " has stopped hurting.");
				Part.Cast = Part.Splint = 0;
			}
		}
	}
	// Inside
	Of.Inside = Of.Inside < 10 ? 0 : Of.Inside * (Of.Inside < 60 ? 70 : 97) / 100;
	for (int Index = 0; Index < OrganCount; ++Index)
	{
		int& Harm = Of.Organs[Index];
		const bool bBrain = Index == static_cast<int>(Organ::Brain);
		if (!bBrain && Harm >= NeedsKnife) { if (Index == static_cast<int>(Organ::Gut)) { bSick = true; Add(Of.Weak, 200.f); } continue; }
		Fades(Harm, (Index <= static_cast<int>(Organ::Brain) || (Index >= static_cast<int>(Organ::LeftLung) && Index <= static_cast<int>(Organ::RightLung)) ? 100.f : 70.f) * How.Rate);
	}
	Of.Blood = std::max(0, Of.Blood - Lost);
	if (How.bFed && Lost < 40) { Of.Blood = std::min(FullBlood, Of.Blood + static_cast<int>(40.f * How.Rate)); }
	if (How.bFed && !bSick) { Fades(Of.Weak, 300.f * How.Rate); }
	if (Of.OutUntil > 0 && How.Hour >= Of.OutUntil) { Of.OutUntil = 0; }
	Fades(Of.Shaken, 5000.f);
	if (BloodRoom(Of) <= 0.f) { Of.OutUntil = How.Hour + 1; }
}

// In words

const char* ToText(BodyPart What) { return FactsOf(What).Name; }
const char* ToText(Organ What) { return FactsOf(What).Name; }
const std::vector<Organ>& OrgansIn(BodyPart Where)
{
	static const std::vector<std::vector<Organ>> List = []()
	{
		std::vector<std::vector<Organ>> Out(static_cast<size_t>(PartCount));
		for (int Index = 0; Index < PartCount; ++Index) { for (const OrganOdds& Next : Behind(static_cast<BodyPart>(Index))) { Out[static_cast<size_t>(Index)].push_back(Next.Which); } }
		return Out;
	}();
	return List[static_cast<size_t>(Where)];
}
int InnerOf(const Body& Of, BodyPart Where)
{
	int Worst = 0;
	for (Organ Next : OrgansIn(Where)) { Worst = std::max(Worst, Of.At(Next)); }
	return Worst;
}

std::string BoneText(BodyPart Where, int Bone)
{
	if (Bone < Cracked) { return std::string(); }
	const int Row = Bone >= Shattered ? 2 : Bone >= Broken ? 1 : 0;
	static const char* const Heads[] = {"a broken nose", "a broken jaw", "a fractured skull"};
	static const char* const Necks[] = {"a sprained neck", "a broken neck", "a broken neck"};
	static const char* const Ribs[] = {"cracked ribs", "broken ribs", "crushed ribs"};
	static const char* const Limbs[] = {"a cracked ", "a broken ", "a shattered "};
	switch (Where)
	{
	case BodyPart::Head: return Heads[Row];
	case BodyPart::Neck: return Necks[Row];
	case BodyPart::Chest: return Ribs[Row];
	default: return Limbs[Row] + std::string(ToText(Where));
	}
}

std::string PartText(const Body& Of, BodyPart Where)
{
	const PartState& Part = Of.At(Where);
	std::string Out;
	const auto Say = [&Out](const std::string& Text)
	{
		std::string Next = Text;
		if (Next[0] >= 'a' && Next[0] <= 'z') { Next[0] = static_cast<char>(Next[0] - 'a' + 'A'); }
		Out += (Out.empty() ? "" : " ") + Next + ".";
	};
	if (Part.Bleeding >= 400) { Say("bleeding badly"); } else if (Part.Bleeding > 0) { Say("bleeding"); }
	if (Part.Bone >= Cracked) { Say(BoneText(Where, Part.Bone) + (Part.Cast ? (FactsOf(Where).bSplint ? ", in a cast" : ", seen by a doctor") : Part.Splint >= 60 ? ", splinted" : Part.Splint ? ", splinted badly" : "")); }
	else if (Part.Bone > 500) { Say("a bruised bone"); }
	if (Part.Lodged) { Say("a bullet is still in there"); }
	if (Part.Skin > 0)
	{
		static const char* const Kinds[] = {"split skin", "a cut", "a stab wound", "a bullet wound", "a bite", "broken skin", "broken skin"};
		static const char* const Deep[] = {"skin split wide open", "a deep cut", "a deep stab wound", "a big bullet wound", "a deep bite", "a deep wound", "a deep wound"};
		Say(std::string(Part.Skin >= Gaping ? Deep[Part.Last] : Kinds[Part.Last]) + (Part.Stitched ? ", stitched" : "") + (Part.Dressed > BandageHours ? ", under a dirty bandage" : Part.Dressed ? ", bandaged" : Part.Dirt > SafeDirt ? ", and it's dirty" : ""));
	}
	if (Part.Burn > 0) { Say(std::string(Part.Burn >= Broken ? "badly " : "") + (Part.Last == static_cast<int>(HitKind::Frost) ? "frostbitten" : "burned")); }
	if (Part.Germs >= Infected) { Say("infected"); } else if (Part.Germs >= Infected / 2) { Say("red and sore"); }
	if (Part.Muscle >= 6000) { Say("torn muscle"); } else if (Part.Muscle >= 2500) { Say("badly bruised"); } else if (Part.Muscle >= 500) { Say("bruised"); }
	for (Organ Next : OrgansIn(Where))
	{
		const int Harm = Of.At(Next);
		if (Harm < 500) { continue; }
		if (Next == Organ::Brain) { Say(Harm >= KnockedOut ? "a bad concussion" : "a concussion"); }
		else { Say(std::string(ToText(Next)) + (Harm >= NeedsKnife ? " torn, and it needs surgery" : Harm >= 2000 ? " badly bruised" : " bruised")); }
	}
	if (Part.Scar >= 500) { Say("never healed right, " + std::to_string(Part.Scar / 100) + "% lost"); }
	return Out;
}

int PartStage(const Body& Of, BodyPart Where)
{
	const PartState& Part = Of.At(Where);
	const int Bone = Part.Cast || Part.Splint ? std::min(Part.Bone, Broken - 1) : Part.Bone; // looked after already
	const int Worst = std::max(std::max(std::max(Part.Skin, Bone), std::max(Part.Burn, Part.Muscle / 2)), std::max(InnerOf(Of, Where), Part.Germs >= Infected / 2 ? Part.Germs : 0));
	const int Stage = Worst >= 7500 ? 4 : Worst >= Broken ? 3 : Worst >= 2000 ? 2 : Worst >= 500 ? 1 : 0;
	return Part.Bleeding >= 400 || Part.Lodged || NeedsStitches(Part) ? std::max(3, Stage) : Part.Bleeding > 0 ? std::max(2, Stage) : Stage;
}
}
