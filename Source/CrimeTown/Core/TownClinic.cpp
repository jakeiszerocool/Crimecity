// Getting hurt and getting better: who gets hit and what comes of it, looking after yourself and others, and the hospital.
// The body itself, and what a hit does to it, is in TownBody.cpp.
#include "TownSim.h"
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int DoctorVisit = 75;
constexpr int StitchCost = 60;
constexpr int CastCost = 140;
constexpr int PillCost = 40;
constexpr int SurgeryCost = 900;
constexpr int BedCost = 150;
constexpr int TherapyCost = 45;
constexpr int AmbulanceCost = 350;
constexpr int BillPayment = 20;    // a day, for as long as you owe the hospital
constexpr int PatientHours = 3;    // before somebody finds a hurt townsperson and calls for help. Twice that at night
constexpr int NumbHours = 8;
constexpr int TherapyRest = 20;
constexpr int TherapyWorth = 800;  // of lasting damage, for each part
constexpr int Improvised = 100;    // added to a body part when the splint is a piece of wood

std::string Dollared(int Amount) { return "$" + std::to_string(Amount); }
std::string Upper(std::string Text) { if (!Text.empty() && Text[0] >= 'a' && Text[0] <= 'z') { Text[0] = static_cast<char>(Text[0] - 'a' + 'A'); } return Text; }
std::string NoArticle(const std::string& Text) { return Text.compare(0, 2, "a ") == 0 ? Text.substr(2) : Text; }
int BrokenIn(const Body& Of) { int Count = 0; for (const PartState& Next : Of.Parts) { if (Next.Bone >= Cracked) { ++Count; } } return Count; }

// Somebody has to do something about this. Bruises and healing wounds are not it.
bool NeedsCare(const Body& Of)
{
	if (NeedsSurgery(Of)) { return true; }
	for (const PartState& Next : Of.Parts)
	{
		if (Next.Bleeding > 0 || NeedsBandage(Next) || NeedsStitches(Next) || NeedsCleaning(Next) || NeedsCast(Next) || Next.Germs >= Infected / 2) { return true; }
	}
	return false;
}

// What can happen when a job goes badly. The worse it goes, the closer the chance comes to Percent.
struct RiskFacts { Task What; HitKind Kind; BodyPart Where; float Force; int Percent; const char* Text; };
const RiskFacts* RiskOf(Task What)
{
	static const RiskFacts List[] = {
		{Task::PourMetal, HitKind::Burn, BodyPart::RightFoot, 34.f, 40, "Metal spits out of the mold and burns through your boot."}, {Task::SetFurnace, HitKind::Burn, BodyPart::RightArm, 22.f, 30, "The furnace door breathes on your arm."},
		{Task::GrindEdges, HitKind::Cut, BodyPart::LeftHand, 26.f, 35, "The wheel catches your knuckles."}, {Task::SetSaw, HitKind::Cut, BodyPart::LeftHand, 44.f, 25, "The blade is still turning when your hand gets there."},
		{Task::LoadLogs, HitKind::Blunt, BodyPart::RightFoot, 60.f, 30, "A log rolls off the bunk and lands on your foot."}, {Task::FellTree, HitKind::Blunt, BodyPart::Chest, 62.f, 30, "It twists and the butt kicks back into you."},
		{Task::MendFence, HitKind::Cut, BodyPart::RightHand, 20.f, 35, "The wire snaps back across your hand."}, {Task::LoadTrailer, HitKind::Blunt, BodyPart::LeftLeg, 82.f, 25, "A steer kicks, and your leg is in the way."},
		{Task::MilkCows, HitKind::Blunt, BodyPart::LeftArm, 42.f, 25, "She kicks the milker off and gets your arm."}, {Task::HoldHose, HitKind::Burn, BodyPart::LeftArm, 30.f, 30, "The fire rolls over you before you get the water on it."},
		{Task::SearchRooms, HitKind::Burn, BodyPart::RightHand, 26.f, 30, "You put your hand on a door that's hotter than it looks."}, {Task::Cook, HitKind::Burn, BodyPart::LeftHand, 14.f, 30, "You grab the pan without thinking."},
		{Task::Exercise, HitKind::Blunt, BodyPart::RightArm, 14.f, 25, "Something pulls in your arm."}, {Task::FixPipes, HitKind::Cut, BodyPart::RightHand, 16.f, 25, "The wrench slips and the pipe takes some skin."},
		{Task::WireRoom, HitKind::Burn, BodyPart::RightHand, 18.f, 25, "That wire was live."}, {Task::HangCabinets, HitKind::Blunt, BodyPart::LeftFoot, 34.f, 25, "The cabinet slides off its screws and onto your foot."},
		{Task::LayFloor, HitKind::Blunt, BodyPart::LeftHand, 28.f, 30, "You hit your thumb instead of the nail."}, {Task::RaiseFrame, HitKind::Blunt, BodyPart::LeftHand, 32.f, 30, "The hammer finds your hand."},
		{Task::DigFooting, HitKind::Cut, BodyPart::RightFoot, 24.f, 20, "The shovel glances off a rock and into your boot."}, {Task::ShingleRoof, HitKind::Blunt, BodyPart::LeftLeg, 92.f, 25, "You slip and come off the roof."}};
	for (const RiskFacts& Next : List) { if (Next.What == What) { return &Next; } }
	return nullptr;
}
}

// Reading a body

const Body* Sim::BodyOf(PersonId Id) const
{
	if (const Player* Human = FindPlayer(Id)) { return &Human->Flesh; }
	const Npc* Person = FindNpc(Id);
	return Person ? &Person->Flesh : nullptr;
}
float Sim::Grit(PersonId Id) const
{
	if (FindPlayer(Id)) { return static_cast<float>(MaxHealth(Id)) / 100.f; }
	const Npc* Person = FindNpc(Id);
	return Person ? std::max(0.75f, (0.8f + 0.005f * static_cast<float>(Person->Looks.Muscle)) * LeanOf(*Person, Bent::Holds)) : 1.f; // ordinary people have 40 muscle
}
bool Sim::IsOut(PersonId Id) const { const Body* Flesh = BodyOf(Id); return Flesh && Clock < Flesh->OutUntil; }

int Sim::HealthOf(PersonId Id) const
{
	const Body* Flesh = BodyOf(Id);
	const Npc* Person = FindNpc(Id);
	if (!Flesh || (Person && !Person->Alive)) { return 0; }
	const float Left = LifeLeft(*Flesh, Grit(Id), Clock);
	return Left <= 0.f ? 0 : std::max(1, static_cast<int>(Left * (Person ? 100.f : static_cast<float>(MaxHealth(Id))) + 0.5f)); // for townspeople, out of 100 however tough they are
}

std::vector<InjuryCard> Sim::InjuriesOf(PersonId Id) const
{
	std::vector<InjuryCard> Out;
	const Body* Flesh = BodyOf(Id);
	if (!Flesh) { return Out; }
	for (int Index = 0; Index < PartCount; ++Index)
	{
		const BodyPart Where = static_cast<BodyPart>(Index);
		const PartState& Part = Flesh->At(Where);
		InjuryCard Next;
		Next.Part = Index;
		Next.Name = Upper(ToText(Where));
		Next.Text = PartText(*Flesh, Where);
		Next.Skin = (std::max(Part.Skin, Part.Burn) + 50) / 100;
		Next.Muscle = (Part.Muscle + 50) / 100;
		Next.Bone = (Part.Bone + 50) / 100;
		Next.Organs = OrgansIn(Where).empty() ? -1 : (InnerOf(*Flesh, Where) + 50) / 100;
		Next.Stage = PartStage(*Flesh, Where);
		Next.Bleeds = Part.Bleeding > 0;
		Next.Dressed = Part.Dressed > 0;
		Next.Held = Part.Cast || Part.Splint;
		Next.Lodged = Part.Lodged > 0;
		Out.push_back(Next);
	}
	return Out;
}

std::vector<BodyAlarm> Sim::AlarmsOf(PersonId PlayerId) const
{
	std::vector<BodyAlarm> Out;
	const Body* Flesh = BodyOf(PlayerId);
	if (!Flesh) { return Out; }
	const auto Add = [&Out](const std::string& Text, int Stage) { BodyAlarm Next; Next.Text = Text; Next.Stage = Stage; Out.push_back(Next); };
	int Seen = 0;
	for (const PartState& Next : Flesh->Parts) { Seen += Next.Bleeding; }
	if (Seen > 0) { Add(Seen >= 400 ? "Bleeding badly" : "Bleeding", Seen >= 400 ? 4 : 2); }
	if (Flesh->Inside >= 60) { Add("Bleeding inside", 4); }
	if (Flesh->Blood < FullBlood * 85 / 100) { Add(Flesh->Blood < FullBlood * 70 / 100 ? "About to faint" : "Light-headed", Flesh->Blood < FullBlood * 70 / 100 ? 4 : 2); }
	for (int Index = 0; Index < PartCount; ++Index)
	{
		const PartState& Part = Flesh->Parts[Index];
		const BodyPart Where = static_cast<BodyPart>(Index);
		if (Part.Bone >= Cracked) { Add(Upper(NoArticle(BoneText(Where, Part.Bone))), Part.Cast || Part.Splint ? 1 : 3); }
		if (Part.Lodged) { Add("Bullet in the " + std::string(ToText(Where)), 3); }
		if (Part.Germs >= Infected) { Add("Infected " + std::string(ToText(Where)), Clock < Flesh->CureUntil ? 1 : 4); }
	}
	if (Flesh->At(Organ::Brain) >= 1000) { Add("Dizzy", 2); }
	if (Flesh->Weak >= 3000) { Add(Flesh->Weak >= 7000 ? "About to collapse" : "Weak", Flesh->Weak >= 7000 ? 4 : 2); }
	const int Pain = PainOf(*Flesh, Clock);
	if (Pain >= 20) { Add(Pain >= 60 ? "In agony" : Pain >= 40 ? "In a lot of pain" : "In pain", Pain >= 60 ? 3 : Pain >= 40 ? 2 : 1); }
	return Out;
}

std::string Sim::ConditionOf(PersonId PlayerId) const
{
	const Player* Who = FindPlayer(PlayerId);
	if (!Who) { return std::string(); }
	const Body& Flesh = Who->Flesh;
	const auto Percent = [](float Value) { return std::to_string(static_cast<int>(100.f * Value + 0.5f)) + "%"; };
	std::string Out = "Blood " + Percent(static_cast<float>(Flesh.Blood) / static_cast<float>(FullBlood));
	if (const int Lost = BleedingOf(Flesh)) { Out += ", losing " + std::to_string(Lost) + " ml an hour"; }
	Out += "\nPain " + std::to_string(PainOf(Flesh, Clock)) + " out of 100";
	if (Clock < Flesh.NumbUntil) { Out += ", painkillers for " + std::to_string(Flesh.NumbUntil - Clock) + " more hours"; }
	if (Clock < Flesh.CureUntil) { Out += "\nOn antibiotics for " + std::to_string(Flesh.CureUntil - Clock) + " more hours"; }
	Out += "\nWalking " + Percent(Walking(Flesh)) + (Walking(Flesh) < 0.7f ? ", too hurt to run" : "") + "\nHands " + Percent(Handiness(Flesh)) + "\nBreath " + Percent(Breathing(Flesh)) + "\nClear head " + Percent(Clearness(Flesh));
	if (Who->HospitalBill > 0) { Out += "\nYou owe the hospital " + Dollared(Who->HospitalBill); }
	return Out;
}

// Getting hurt

HitReport Sim::Injure(PersonId Id, const Hit& What)
{
	Player* Human = FindPlayer(Id);
	Npc* Person = FindNpc(Id);
	if (!Human && (!Person || !Person->Alive)) { return HitReport(); }
	Body& Flesh = Human ? Human->Flesh : Person->Flesh;
	const bool bWasOut = IsOut(Id);
	const HitReport Out = HurtBody(Flesh, What, Grit(Id), Clock, static_cast<unsigned>(Roll() * 16777215.f));
	if (!Human)
	{
		if (Person->HurtHour < 0) { Person->HurtHour = Clock; }
		if (IsOut(Id) && !bWasOut) { Person->DownSince = Clock; }
		return Out;
	}
	if (!Out.Text.empty()) { Tell(Id, "You have " + Out.Text + (Flesh.At(What.Where).Bleeding >= 400 ? ", and it's bleeding badly." : ".")); }
	if (Out.bBroke || Out.Skin >= Gaping || Out.Inner >= 1000 || Out.bOut) { Scare(*Human, Dread::Violence); }
	Strain(*Human, 1 + static_cast<int>(What.Force) / 10);
	return Out;
}

HitReport Sim::Punch(PersonId PlayerId, PersonId NpcId, BodyPart Where, const std::vector<PersonId>& Witnesses)
{
	const Npc* Before = FindNpc(NpcId);
	if (!Before || !Before->Alive || !FindPlayer(PlayerId)) { return HitReport(); }
	const bool bFresh = Before->HurtHour != Clock || Before->HurtBy != PlayerId; // one beating is one memory, not one for every punch
	const Place Here = Before->Where;
	if (!IsOut(NpcId)) { WakeUp(NpcId); }
	Hit Fist;
	Fist.Where = Where;
	Fist.Force = static_cast<float>(PunchDamage(PlayerId));
	Fist.Dirt = 10;
	const HitReport Out = Injure(NpcId, Fist);
	Npc& Person = *FindNpc(NpcId);
	Person.HurtBy = PlayerId;
	Person.HurtHour = Clock;
	if (Out.bDead) { Commit(Deed::Kill, PlayerId, NpcId, Here, Witnesses); }
	else if (bFresh) { Commit(Deed::Hurt, PlayerId, NpcId, Here, Witnesses); }
	return Out;
}

HitReport Sim::Attacked(PersonId PlayerId, PersonId NpcId)
{
	const Npc* Person = FindNpc(NpcId);
	Player* Who = FindPlayer(PlayerId);
	if (!Person || !Who || !Person->Alive || IsOut(NpcId)) { return HitReport(); }
	Hit Blow;
	Blow.Where = PartByChance(Roll());
	Blow.Force = (18.f + 14.f * Person->Personality.Bravery) * (0.8f + 0.005f * static_cast<float>(Person->Looks.Muscle)) * (0.7f + 0.6f * Roll()) * Handiness(Person->Flesh);
	const HitReport Out = Injure(PlayerId, Blow);
	PickUp(*Who);
	return Out;
}

// Feet first. From one story up you limp, from two you break something, and from three you wake up in the hospital.
void Sim::Fell(PersonId PlayerId, float Meters)
{
	Player* Who = FindPlayer(PlayerId);
	if (!Who || !(Meters > 2.5f)) { return; }
	const bool bLeft = Roll() < 0.5f;
	Hit Floor;
	Floor.Force = 14.f * (Meters - 1.5f) * (0.8f + 0.4f * Roll());
	Floor.Where = bLeft ? BodyPart::LeftFoot : BodyPart::RightFoot;
	Hit Foot = Floor;
	Foot.Force *= 0.75f;
	Injure(PlayerId, Foot);
	Floor.Where = bLeft ? BodyPart::LeftLeg : BodyPart::RightLeg;
	Injure(PlayerId, Floor);
	if (Meters > 6.f)
	{
		Floor.Force *= 0.6f;
		Floor.Where = bLeft ? BodyPart::RightLeg : BodyPart::LeftLeg;
		Injure(PlayerId, Floor);
		Floor.Where = Roll() < 0.5f ? BodyPart::Chest : BodyPart::Head;
		Injure(PlayerId, Floor);
	}
	PickUp(*Who);
}

std::string Sim::Mishap(Player& Who, Task What, float Quality)
{
	const RiskFacts* Risk = RiskOf(What);
	if (!Risk || Quality >= 0.5f || Roll() * 100.f >= static_cast<float>(Risk->Percent) * (1.f - 2.f * Quality)) { return std::string(); }
	Hit Next;
	Next.Where = Risk->Where;
	Next.Kind = Risk->Kind;
	Next.Force = Risk->Force * (0.8f + 0.4f * Roll());
	Next.Dirt = 40;
	Injure(Who.Id, Next);
	return std::string(" ") + Risk->Text;
}

// Nobody dies for good. An ambulance comes, somebody has been through your pockets, and the bill is on the table when you wake up.
void Sim::PickUp(Player& Who)
{
	if (LifeLeft(Who.Flesh, Grit(Who.Id), Clock) > 0.f) { return; }
	Body& Flesh = Who.Flesh;
	const bool bInside = InCustody(Who.Id);
	std::string Done;
	int Bill = PriceAt(HospitalWork, AmbulanceCost) + CareCost(Flesh, &Done);
	if (NeedsSurgery(Flesh)) { Bill += PriceAt(HospitalWork, SurgeryCost); Done += Done.empty() ? "surgery" : " and surgery"; }
	TreatAll(Flesh, Clock);
	Operate(Flesh);
	Stabilize(Flesh, Grit(Who.Id));
	Who.Hunger = std::min(Who.Hunger, 40);
	Who.Cold = 0;
	Who.Game.Active = false;
	Who.OnShift = 0;
	if (bInside)
	{
		Felt(Who, Moment::CloseCall);
		Tell(Who.Id, "Everything goes black. You wake up in the infirmary.");
		return;
	}
	const int Lost = LoseCarried(Who.Id);
	StepOutside(Who.Id);
	Who.HospitalBill += Bill;
	Who.Rescued = 1;
	Who.Asleep = 8;
	Who.InHospital = Clock + 9;
	Tell(Who.Id, "Everything goes black. An ambulance takes you to the hospital." + (Done.empty() ? std::string() : " You get " + Done + ".") + " The bill is " + Dollared(Bill) + "." + (Lost > 0 ? " The " + Dollared(Lost) + " you were carrying is gone." : ""));
}

bool Sim::TakeRescue(PersonId PlayerId)
{
	Player* Who = FindPlayer(PlayerId);
	if (!Who || !Who->Rescued) { return false; }
	Who->Rescued = 0;
	return true;
}

// Looking after yourself

int Sim::MedicSkill(const Player& Who) const
{
	return Who.Traits[static_cast<int>(Base::Smarts)] - 1 + (HasDegree(Who, Course::Paramedic) ? 5 : 0) + std::min(4, Who.Feats[static_cast<int>(Feat::Patched)] / 3);
}

bool Sim::UseUp(Player& Who, int Thing)
{
	const auto Held = Who.Bag.find(Thing);
	if (Held == Who.Bag.end()) { return false; }
	if (--Held->second.Count <= 0) { Who.Bag.erase(Held); }
	return true;
}

int Sim::CareCost(const Body& Of, std::string* What) const
{
	int Total = 0, Stitches = 0, Casts = 0;
	bool bPills = false, bDressing = false;
	for (const PartState& Next : Of.Parts)
	{
		if (NeedsStitches(Next)) { ++Stitches; }
		if (NeedsCast(Next)) { ++Casts; }
		bPills = bPills || (Next.Germs >= Infected / 2 && Clock >= Of.CureUntil);
		bDressing = bDressing || Next.Bleeding > 0 || NeedsBandage(Next) || NeedsCleaning(Next);
	}
	if (Stitches + Casts == 0 && !bPills && !bDressing) { return 0; }
	Total = DoctorVisit + StitchCost * Stitches + CastCost * Casts + (bPills ? PillCost : 0);
	if (What)
	{
		std::vector<std::string> Parts;
		if (bDressing) { Parts.push_back("clean bandages"); }
		if (Stitches) { Parts.push_back("stitches"); }
		if (Casts) { Parts.push_back(Casts == 1 ? "a broken bone set" : std::to_string(Casts) + " broken bones set"); }
		if (bPills) { Parts.push_back("antibiotics"); }
		for (size_t Index = 0; Index < Parts.size(); ++Index) { *What += (Index == 0 ? "" : Index + 1 == Parts.size() ? " and " : ", ") + Parts[Index]; }
	}
	return PriceAt(HospitalWork, Total);
}

void Sim::CareChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const auto Offer = [&Out](Act What, const std::string& Label, int Extra = 0) { Choice Next; Next.What = What; Next.Extra = Extra; Next.Label = Label; Out.push_back(Next); };
	const auto Carries = [&Who](const char* Name) { return Who.Bag.count(ThingCalled(Name)) > 0; };
	const Body& Flesh = Who.Flesh;
	const bool bTap = Who.Inside != -1 && Who.Inside == HomeNumber(Who.Id) && (Here.At == Corner::Any || Here.At == Corner::Bath);
	for (int Index = 0; Index < PartCount; ++Index)
	{
		const PartState& Part = Flesh.Parts[Index];
		const BodyPart Where = static_cast<BodyPart>(Index);
		const std::string Name = std::string("your ") + ToText(Where);
		if (NeedsBandage(Part) || Part.Bleeding > 0) { Offer(Act::Bandage, Carries("a bandage") ? "Bandage " + Name : "Tie a strip of your shirt around " + Name, Index); }
		if (NeedsCleaning(Part) && (bTap || Carries("a bottle of disinfectant"))) { Offer(Act::CleanWound, (Carries("a bottle of disinfectant") ? "Disinfect " : "Wash ") + Name + (Carries("a bottle of disinfectant") ? "" : " with soap and water"), Index); }
		if (Part.Lodged && Carries("a suture kit")) { Offer(Act::TakeOutBullet, "Dig the bullet out of " + Name, Index); }
		else if (NeedsStitches(Part) && Carries("a suture kit")) { Offer(Act::StitchWound, "Stitch up " + Name, Index); }
		if (NeedsSplint(Part, Where) && (Carries("a splint") || Who.Boards > 0 || Who.Logs > 0)) { Offer(Act::SplintBone, "Splint " + Name + (Carries("a splint") ? "" : " with a piece of wood"), Index); }
	}
	if (Carries("a painkiller") && Clock >= Flesh.NumbUntil && PainOf(Flesh, Clock) >= 10) { Offer(Act::TakePills, "Take a painkiller"); }

	const Npc* Person = FindNpc(Here.Who);
	if (Person && Person->Alive && Person->HeldBy == Nobody && NeedsCare(Person->Flesh)) { Offer(Act::HelpHurt, "Give them first aid"); }

	if (Here.Work != HospitalWork || Who.Inside != -1) { return; }
	std::string What;
	const int Cost = CareCost(Flesh, &What);
	if (Cost > 0) { Offer(Act::SeeDoctor, "See a doctor (" + Dollared(Cost) + "): " + What); }
	else if (Clock < Who.SickUntil) { Offer(Act::SeeDoctor, "See a doctor (" + Dollared(PriceAt(HospitalWork, DoctorVisit)) + ")"); }
	if (NeedsSurgery(Flesh)) { Offer(Act::Surgery, "Have surgery (" + Dollared(PriceAt(HospitalWork, SurgeryCost)) + ")"); }
	if (HealthOf(Who.Id) < MaxHealth(Who.Id) * 9 / 10 || Clock < Who.SickUntil) { Offer(Act::HospitalBed, "Stay the night in a hospital bed (" + Dollared(PriceAt(HospitalWork, BedCost)) + "). You heal faster here"); }
	if (StiffnessOf(Flesh) > 0 && BrokenIn(Flesh) == 0 && Clock - Who.LastTherapy >= TherapyRest) { Offer(Act::Therapy, "Do physical therapy (" + Dollared(PriceAt(HospitalWork, TherapyCost)) + ")"); }
	if (Who.HospitalBill > 0 && Who.Carried + Who.Stashed > 0) { Offer(Act::PayHospital, "Pay " + Dollared(std::min(Who.HospitalBill, Who.Carried + Who.Stashed)) + " of the " + Dollared(Who.HospitalBill) + " you owe the hospital"); }
}

std::string Sim::DoCare(Player& Who, const Nearby& Here, Act What, int Extra)
{
	Body& Flesh = Who.Flesh;
	PartState& Part = Flesh.Parts[std::max(0, std::min(PartCount - 1, Extra))];
	// The hospital treats you either way. What you can't pay goes on a bill.
	const auto Charge = [&](int Cost) { const bool bPaid = Pay(Who, Cost); if (!bPaid) { Who.HospitalBill += Cost; } return bPaid ? std::string() : " You can't pay, so they send you a bill for " + Dollared(Cost) + "."; };
	switch (What)
	{
	case Act::Bandage:
	{
		const bool bClean = UseUp(Who, ThingCalled("a bandage"));
		const int Before = Part.Bleeding;
		PutBandage(Part, bClean);
		if (!bClean) { Who.Outfit = 0; }
		++Who.Feats[static_cast<int>(Feat::Patched)];
		return Part.Bleeding > 0 ? "It slows down, but it doesn't stop. That needs stitches." : Before > 0 ? "You press down until it stops." : bClean ? "That should keep the dirt out." : "It isn't clean, but it holds.";
	}
	case Act::CleanWound:
	{
		const bool bProperly = UseUp(Who, ThingCalled("a bottle of disinfectant"));
		CleanWound(Part, bProperly);
		Strain(Who, 3);
		return bProperly ? "It burns like fire, which means it's working." : "Soap, warm water and a lot of swearing.";
	}
	case Act::StitchWound: UseUp(Who, ThingCalled("a suture kit")); BeginGame(Who, Task::StitchUp, Here, Extra); return std::string();
	case Act::TakeOutBullet: BeginGame(Who, Task::DigOut, Here, Extra); return std::string();
	case Act::SplintBone:
	{
		const bool bReal = UseUp(Who, ThingCalled("a splint"));
		if (!bReal) { --(Who.Boards > 0 ? Who.Boards : Who.Logs); }
		BeginGame(Who, Task::SetBone, Here, Extra + (bReal ? 0 : Improvised));
		return std::string();
	}
	case Act::TakePills:
		UseUp(Who, ThingCalled("a painkiller"));
		Flesh.NumbUntil = Clock + NumbHours;
		return "In a while it's only a dull ache. It isn't healed, so don't act like it is.";
	case Act::HelpHurt: BeginGame(Who, Task::FirstAid, Here); return std::string();
	case Act::SeeDoctor:
	{
		const int Cost = CareCost(Flesh);
		const std::string Owed = Charge(Cost > 0 ? Cost : PriceAt(HospitalWork, DoctorVisit));
		TreatAll(Flesh, Clock);
		Who.SickUntil = std::min(Who.SickUntil, Clock);
		return (Cost > 0 ? "They clean you up, patch you together and tell you to take it easy." : "Ten minutes and one shot. You'll be fine by tonight.") + Owed;
	}
	case Act::Surgery:
	{
		const std::string Owed = Charge(PriceAt(HospitalWork, SurgeryCost));
		Operate(Flesh);
		TreatAll(Flesh, Clock);
		Who.Asleep = 8;
		Who.InHospital = Clock + 9;
		Who.OnShift = 0;
		return "You count backward from ten and get to seven." + Owed;
	}
	case Act::HospitalBed:
	{
		const std::string Owed = Charge(PriceAt(HospitalWork, BedCost));
		Who.Asleep = 8;
		Who.InHospital = Clock + 9;
		Who.OnShift = 0;
		return "Clean sheets, and somebody checks on you every hour." + Owed;
	}
	case Act::Therapy:
	{
		const std::string Owed = Charge(PriceAt(HospitalWork, TherapyCost));
		for (PartState& Next : Flesh.Parts) { Next.Scar = std::max(0, Next.Scar - TherapyWorth); }
		Who.LastTherapy = Clock;
		Tire(Who, 8, 6);
		return (StiffnessOf(Flesh) > 0 ? "It hurts, and it bends a little further than yesterday." : "Everything moves the way it used to.") + Owed;
	}
	default:
	{
		const int Amount = std::min(Who.HospitalBill, Who.Carried + Who.Stashed);
		if (!Pay(Who, Amount)) { return std::string(); }
		Who.HospitalBill -= Amount;
		return Who.HospitalBill == 0 ? "Paid in full." : "That's a start. You still owe " + Dollared(Who.HospitalBill) + ".";
	}
	}
}

// How treating yourself by hand turned out

std::string Sim::Treated(Player& Who, Task What, int Subject, float Quality)
{
	const int Index = std::max(0, std::min(PartCount - 1, Subject % Improvised));
	PartState& Part = Who.Flesh.Parts[Index];
	++Who.Feats[static_cast<int>(Feat::Patched)];
	Strain(Who, Clock < Who.Flesh.NumbUntil ? 3 : 8);
	switch (What)
	{
	case Task::StitchUp:
		SewWound(Part, Quality);
		return Quality >= 0.75f ? "Small, even stitches. It'll barely show." : Quality >= 0.4f ? "Crooked, but closed." : "It looks like a baseball, and it will leave a mark.";
	case Task::SetBone:
		SplintBone(Part, Quality * (Subject >= Improvised ? 0.8f : 1.f));
		return Part.Splint >= 75 ? "Straight and tight. Now it needs time and food." : Part.Splint >= 40 ? "It holds. Whether it's straight is another question." : "That isn't how it used to look. A doctor could set it properly.";
	default:
		if (Quality < 0.5f) { Part.Muscle = std::min(Ruined, Part.Muscle + 800); Part.Bleeding += 60; return "You can't get hold of it, and now it's bleeding more."; }
		Part.Lodged = 0;
		Part.Bleeding += 40;
		return "It drops into the sink with a clink. Now close the hole.";
	}
}

std::string Sim::FirstAided(Player& Who, PersonId NpcId, float Quality)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive) { return std::string(); }
	const bool bBandage = UseUp(Who, ThingCalled("a bandage"));
	for (PartState& Next : Person->Flesh.Parts)
	{
		if (Next.Bleeding > 0 || NeedsBandage(Next)) { PutBandage(Next, bBandage); }
		if (Quality >= 0.5f && Next.Bleeding > 0) { Next.Bleeding /= 2; }
		if (Quality >= 0.5f && Next.Bone >= Cracked && !Next.Cast && !Next.Splint) { SplintBone(Next, Quality); }
	}
	++Who.Feats[static_cast<int>(Feat::Patched)];
	Practise(Who.Id, Skill::Work, 4);
	const std::string Name = Person->Name;
	if (Quality < 0.4f) { return "You do what you can for " + Name + ". It isn't much."; }
	if (Person->HurtBy == Who.Id) { return Name + " lets you, and doesn't look at you once."; }
	Commit(Deed::Kindness, Who.Id, NpcId, Person->Where, {});
	Felt(Who, Moment::HelpedSomebody);
	return Name + " is breathing easier. You did that.";
}

// Every hour

void Sim::UpdateBody(Player& Who)
{
	if (!Who.Ready) { return; }
	Body& Flesh = Who.Flesh;
	if (Who.HospitalBill > 0 && Clock % 24 == 8 && !InCustody(Who.Id))
	{
		const int Due = std::min(Who.HospitalBill, BillPayment);
		if (Pay(Who, Due)) { Who.HospitalBill -= Due; if (Who.HospitalBill == 0) { Tell(Who.Id, "Your hospital bill is paid off."); } }
		else { Strain(Who, 5); }
	}
	if (Who.Hunger >= 100) { Flesh.Weak = std::min(Ruined, Flesh.Weak + 400); }
	if (Who.Cold >= 100)
	{
		Flesh.Weak = std::min(Ruined, Flesh.Weak + 500);
		// Fingers and toes go first.
		static const BodyPart Ends[] = {BodyPart::LeftFoot, BodyPart::RightFoot, BodyPart::LeftHand, BodyPart::RightHand};
		Hit Frozen;
		Frozen.Kind = HitKind::Frost;
		Frozen.Force = 8.f;
		Frozen.Dirt = 0;
		Frozen.Where = Ends[std::min(3, static_cast<int>(Roll() * 4.f))];
		if (Flesh.At(Frozen.Where).Burn == 0) { Tell(Who.Id, std::string("You can't feel your ") + ToText(Frozen.Where) + " anymore."); }
		HurtBody(Flesh, Frozen, Grit(Who.Id), Clock, static_cast<unsigned>(Roll() * 16777215.f));
	}
	if (!IsHurt(Flesh)) { return; }
	if (InCustody(Who.Id) && NeedsCare(Flesh))
	{
		TreatAll(Flesh, Clock);
		Operate(Flesh);
		Tell(Who.Id, "The nurse in the infirmary patches you up.");
	}

	Upkeep How;
	How.Hour = Clock;
	How.bFed = Who.Hunger < 85 && Who.Cold < 85;
	How.bResting = Who.Asleep > 0 && (Clock <= Who.InHospital || Who.Inside != -1);
	How.Rate = Clock <= Who.InHospital && Who.Asleep > 0 ? 3.f : How.bResting ? 2.f : Who.OnShift ? 0.6f : 1.f;
	How.Rate *= (Who.Hunger >= 70 ? 0.6f : 1.f) * (Who.Tired >= 85 ? 0.7f : 1.f) * (Clock < Who.SickUntil ? 0.7f : 1.f);
	const int Bones = BrokenIn(Flesh);
	if (std::any_of(std::begin(Flesh.Parts), std::end(Flesh.Parts), [](const PartState& Next) { return Next.Bleeding >= 60; })) { Tell(Who.Id, "You're losing blood. Put something on it."); }
	if (Flesh.Inside >= 60) { Tell(Who.Id, "You're pale and cold, and you can't see why. Something is bleeding inside. Get to the hospital."); }
	std::vector<std::string> News;
	HealBody(Flesh, How, News);
	for (const std::string& Next : News) { Tell(Who.Id, Next); }
	if (BrokenIn(Flesh) < Bones) { Felt(Who, Moment::Mended); }
	PickUp(Who);
}

void Sim::UpdatePatients()
{
	std::vector<PersonId> Lost;
	for (Npc& Person : People)
	{
		if (!Person.Alive || !IsHurt(Person.Flesh)) { continue; }
		Upkeep How;
		How.Hour = Clock;
		std::vector<std::string> News;
		const bool bWasOut = Person.Flesh.OutUntil > 0;
		HealBody(Person.Flesh, How, News);
		if (IsOut(Person.Id) && !bWasOut) { Person.DownSince = Clock; } // lost too much blood
		if (IsDead(Person.Flesh)) { Lost.push_back(Person.Id); continue; }
		// Somebody finds them, or they drag themselves to the hospital. Nobody does that for a captive.
		if (Person.HeldBy == Nobody && Clock - Person.HurtHour >= (Clock % 24 < 6 ? 2 * PatientHours : PatientHours) && NeedsCare(Person.Flesh)) { TreatAll(Person.Flesh, Clock); Operate(Person.Flesh); }
		if (!IsHurt(Person.Flesh)) { Person.Flesh = Body(); Person.HurtBy = Nobody; Person.HurtHour = -1; }
	}
	for (PersonId Id : Lost)
	{
		Npc& Person = *FindNpc(Id);
		if (Person.HurtBy != Nobody) { Commit(Deed::Kill, Person.HurtBy, Id, Person.Where, {}); Tell(Person.HurtBy, NameOf(Id) + " died of what you did to them."); }
		else { Person.Alive = false; }
	}
}
}
