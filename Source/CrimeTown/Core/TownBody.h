// A body in layers: skin, muscle, bone, and the organs underneath. A hit goes in from the outside, each layer takes its share
// and passes on the rest. Nothing here knows about the town. What people do about injuries is in TownClinic.cpp.
#pragma once
#include <string>
#include <vector>

namespace Town
{
// All of these are saved by number.
enum class BodyPart { Head, Neck, Chest, Belly, LeftArm, RightArm, LeftHand, RightHand, LeftLeg, RightLeg, LeftFoot, RightFoot, Count };
enum class Organ { Brain, Throat, Spine, Heart, LeftLung, RightLung, Liver, Spleen, Kidneys, Gut, Count };
enum class HitKind { Blunt, Cut, Stab, Bullet, Bite, Burn, Frost, Count };
constexpr int PartCount = static_cast<int>(BodyPart::Count);
constexpr int OrganCount = static_cast<int>(Organ::Count);

// Damage runs from 0, unhurt, to Ruined. That is hundredths of a percent, so slow healing still moves it every hour.
constexpr int Ruined = 10000;
constexpr int Cracked = 2500; // bones
constexpr int Broken = 5000;
constexpr int Shattered = 8500;
constexpr int Gaping = 3000;    // skin open this far doesn't close without stitches
constexpr int Infected = 5000;  // germs
constexpr int FullBlood = 5000; // milliliters
constexpr int FaintBlood = 3000;
constexpr int DeadBlood = 2500;

struct PartState
{
	int Skin = 0;     // how far it is open
	int Muscle = 0;   // bruised or torn
	int Bone = 0;
	int Burn = 0;     // burned or frozen
	int Bleeding = 0; // milliliters an hour
	int Dirt = 0;     // 0..100, what got into it
	int Germs = 0;    // what came of that
	int Lodged = 0;   // a bullet is still in there
	int Dressed = 0;  // hours the bandage has been on, plus one. 0 is no bandage
	int Stitched = 0; // how well, 1..100. 0 is not
	int Splint = 0;   // how straight the bone is held, 1..100. 0 is not at all
	int Cast = 0;     // set by a doctor
	int Scar = 0;     // what never comes back by itself
	int Last = 0;     // HitKind of the worst thing that happened to it
};

struct Body
{
	PartState Parts[PartCount];
	int Organs[OrganCount] = {};
	int Blood = FullBlood;
	int Inside = 0;    // milliliters an hour, bleeding nobody can bandage
	int Weak = 0;      // starved, frozen or poisoned by an infection
	int Shaken = 0;    // winded and dazed. Catching your breath fixes it
	int OutUntil = 0;  // out cold until this hour
	int NumbUntil = 0; // painkillers
	int CureUntil = 0; // antibiotics

	PartState& At(BodyPart Where) { return Parts[static_cast<int>(Where)]; }
	const PartState& At(BodyPart Where) const { return Parts[static_cast<int>(Where)]; }
	int& At(Organ Which) { return Organs[static_cast<int>(Which)]; }
	int At(Organ Which) const { return Organs[static_cast<int>(Which)]; }
};
std::vector<int*> BodyNumbers(Body& Of); // everything above, in save order

struct Hit
{
	BodyPart Where = BodyPart::Chest;
	HitKind Kind = HitKind::Blunt;
	float Force = 20.f; // an untrained punch is about 25, a bat 70, a pistol 110
	int Dirt = 20;      // 0..100, how dirty whatever did it is
};

// What one hit did, layer by layer.
struct HitReport
{
	int Skin = 0;
	int Muscle = 0;
	int Bone = 0;
	int Burn = 0;
	int Inner = 0;       // to the organ it reached
	Organ Reached = Organ::Count;
	bool bBroke = false; // a bone gave way
	bool bLodged = false;
	bool bOut = false;   // knocked out by this
	bool bDead = false;
	std::string Text;    // the worst of it in words, or nothing when it was only a bruise
};

// Grit is 1 for an ordinary person and up to 2 for the toughest: thicker muscle, denser bone, more pain before they drop.
// Dice decide what a blade meets on the way in. The same number always gives the same wound.
HitReport HurtBody(Body& Of, const Hit& What, float Grit, int Hour, unsigned Dice);

BodyPart PartAt(float Height, float Side); // Height 0 at the soles to 1 at the crown, Side -1 their left to 1 their right
BodyPart PartByChance(float Roll);         // bigger parts get hit more. Roll is 0..1

// How the body holds up. All of these are 1 when nothing is wrong and fall toward 0.
float LifeLeft(const Body& Of, float Grit, int Hour); // 0 is out cold or worse
float Walking(const Body& Of);
float Handiness(const Body& Of);
float Breathing(const Body& Of);
float Clearness(const Body& Of); // of the head
int PainOf(const Body& Of, int Hour); // 0..100, less with painkillers
bool IsDead(const Body& Of);
bool IsHurt(const Body& Of);     // anything at all worth keeping track of
int BleedingOf(const Body& Of);  // milliliters an hour, seen and unseen

// One hour of healing, or of getting worse. Rate is 1 for somebody fed and up and about, more in bed, less when hungry.
struct Upkeep
{
	float Rate = 1.f;
	bool bFed = true;
	bool bResting = false; // off your feet
	int Hour = 0;
};
void HealBody(Body& Of, const Upkeep& How, std::vector<std::string>& News);

// Treatment. Quality is 0..1.
bool NeedsBandage(const PartState& Of);
bool NeedsCleaning(const PartState& Of);
bool NeedsStitches(const PartState& Of);
bool NeedsSplint(const PartState& Of, BodyPart Where);
bool NeedsCast(const PartState& Of);
bool NeedsSurgery(const Body& Of);
void PutBandage(PartState& Of, bool bClean);
void CleanWound(PartState& Of, bool bProperly);
void SewWound(PartState& Of, float Quality);
void SplintBone(PartState& Of, float Quality);
void Operate(Body& Of);                 // organs, bullets and shattered bones
void TreatAll(Body& Of, int Hour);      // everything a hospital does short of that
void Stabilize(Body& Of, float Grit);   // enough hours on the table to wake up from it
int StiffnessOf(const Body& Of);        // all lasting damage added up

// In words
const char* ToText(BodyPart What);  // "left arm"
const char* ToText(Organ What);     // "left lung"
std::string BoneText(BodyPart Where, int Bone); // "broken ribs"
std::string PartText(const Body& Of, BodyPart Where); // everything wrong with it, or nothing
int PartStage(const Body& Of, BodyPart Where); // 0 fine to 4 very bad, for the picture
int InnerOf(const Body& Of, BodyPart Where);   // the worst hurt organ in there
const std::vector<Organ>& OrgansIn(BodyPart Where);
}
