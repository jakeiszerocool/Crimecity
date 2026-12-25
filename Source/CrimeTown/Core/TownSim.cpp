#include "TownSim.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace Town
{
namespace
{
constexpr size_t MaxMemories = 60;
constexpr float RetellCertainty = 0.8f;
constexpr float NameLostBelow = 0.45f;

const char* const PlaceNames[] = {"home", "motel", "city", "sales center"};
const char* const DeedNames[] = {"was kind to", "insulted", "threatened", "robbed", "hurt", "killed"};
const char* const RoleNames[] = {"civilian", "store clerk", "cop", "gangster"};
const char* const NeedNames[] = {"money", "safety", "food", "company"};
const char* const ReactionNames[] = {"normal", "friendly", "refuses to deal", "flees", "fights", "tries to arrest"};
const char* const SkillNames[] = {"muscle", "sneaking", "charm"};

// How a deed feels to the person it was done to: trust, fear, respect.
const Opinion DeedImpact[] = {
	{12.f, -4.f, 4.f}, {-15.f, 0.f, -8.f}, {-25.f, 25.f, -5.f},
	{-45.f, 35.f, -10.f}, {-60.f, 45.f, -15.f}, {-90.f, 70.f, -20.f}};

float Clamp(float Value, float Low, float High) { return std::max(Low, std::min(High, Value)); }

std::string Clean(std::string Text)
{
	for (char& Letter : Text)
	{
		if (Letter == '\t' || Letter == '\n' || Letter == '\r') { Letter = ' '; }
	}
	return Text;
}

std::string Num(float Value)
{
	char Buffer[32];
	std::snprintf(Buffer, sizeof(Buffer), "%.4f", Value);
	return Buffer;
}
std::string Num(int Value) { return std::to_string(Value); }

std::vector<std::string> Split(const std::string& Text, char Mark)
{
	std::vector<std::string> Parts(1);
	for (char Letter : Text)
	{
		if (Letter == Mark) { Parts.emplace_back(); }
		else { Parts.back() += Letter; }
	}
	return Parts;
}
int Int(const std::string& Text) { return std::atoi(Text.c_str()); }
float Real(const std::string& Text) { return static_cast<float>(std::atof(Text.c_str())); }
bool InRange(int Value, int Count) { return Value >= 0 && Value < Count; }

std::string PackGig(const Gig& J)
{
	return Num(J.Id) + "\t" + Num(static_cast<int>(J.Kind)) + "\t" + Num(static_cast<int>(J.State)) + "\t" + Num(J.Giver) + "\t" + Num(J.Target)
		+ "\t" + Num(J.Taker) + "\t" + Num(J.Pay) + "\t" + Num(J.Due) + "\t" + Clean(J.Text);
}
bool UnpackGig(const std::vector<std::string>& F, Gig& J)
{
	if (F.size() != 10 || !InRange(Int(F[2]), static_cast<int>(GigKind::Count)) || !InRange(Int(F[3]), static_cast<int>(GigState::Count))) { return false; }
	J.Id = Int(F[1]); J.Kind = static_cast<GigKind>(Int(F[2])); J.State = static_cast<GigState>(Int(F[3])); J.Giver = Int(F[4]); J.Target = Int(F[5]);
	J.Taker = Int(F[6]); J.Pay = Int(F[7]); J.Due = Int(F[8]); J.Text = F[9];
	return true;
}
}

const char* ToText(Place Value) { return PlaceNames[static_cast<int>(Value)]; }
const char* ToText(Deed Value) { return DeedNames[static_cast<int>(Value)]; }
const char* ToText(Role Value) { return RoleNames[static_cast<int>(Value)]; }
const char* ToText(Need Value) { return NeedNames[static_cast<int>(Value)]; }
const char* ToText(Reaction Value) { return ReactionNames[static_cast<int>(Value)]; }
const char* ToText(Skill Value) { return SkillNames[static_cast<int>(Value)]; }

Sim::Sim(unsigned Seed) : RandomState(Seed * 2654435761ULL + 1ULL) {}

float Sim::Roll()
{
	RandomState = RandomState * 6364136223846793005ULL + 1442695040888963407ULL;
	return static_cast<float>((RandomState >> 40) & 0xFFFFFF) / 16777216.f;
}

PersonId Sim::AddNpc(const Npc& Template)
{
	People.push_back(Template);
	People.back().Id = NextId++;
	return People.back().Id;
}

PersonId Sim::AddPlayer(const std::string& Name)
{
	Player Fresh;
	Fresh.Id = NextId++;
	Fresh.Name = Name;
	Humans.push_back(Fresh);
	return Fresh.Id;
}

void Sim::SetTie(PersonId A, PersonId B, const std::string& AIsBs, const std::string& BIsAs)
{
	Npc* First = FindNpc(A);
	Npc* Second = FindNpc(B);
	if (!First || !Second) { return; }
	First->Ties[B] = BIsAs;
	Second->Ties[A] = AIsBs;
	First->Opinions[B].Trust = 60.f;
	Second->Opinions[A].Trust = 60.f;
}

const Npc* Sim::FindNpc(PersonId Id) const
{
	for (const Npc& Person : People) { if (Person.Id == Id) { return &Person; } }
	return nullptr;
}
Npc* Sim::FindNpc(PersonId Id) { return const_cast<Npc*>(static_cast<const Sim*>(this)->FindNpc(Id)); }

const Player* Sim::FindPlayer(PersonId Id) const
{
	for (const Player& Person : Humans) { if (Person.Id == Id) { return &Person; } }
	return nullptr;
}
Player* Sim::FindPlayer(PersonId Id) { return const_cast<Player*>(static_cast<const Sim*>(this)->FindPlayer(Id)); }

std::string Sim::NameOf(PersonId Id) const
{
	if (const Npc* Person = FindNpc(Id)) { return Person->Name; }
	if (const Player* Person = FindPlayer(Id)) { return Person->Name; }
	return "someone";
}

int Sim::Commit(Deed What, PersonId Actor, PersonId Target, Place Where, const std::vector<PersonId>& Witnesses)
{
	TruthEvent Fact;
	Fact.Id = static_cast<int>(Log.size()) + 1;
	Fact.What = What;
	Fact.Actor = Actor;
	Fact.Target = Target;
	Fact.Where = Where;
	Fact.Hour = Clock;

	Memory Seen;
	Seen.EventId = Fact.Id;
	Seen.What = What;
	Seen.Actor = Actor;
	Seen.Target = Target;
	Seen.Where = Where;
	Seen.Hour = Clock;

	Npc* Victim = FindNpc(Target);
	if (Victim && Victim->Alive)
	{
		if (What == Deed::Kill) { Victim->Alive = false; }
		else
		{
			Seen.How = Source::DoneToMe;
			Learn(*Victim, Seen);
		}
	}
	Seen.How = Source::Saw;
	for (PersonId Id : Witnesses)
	{
		Npc* Witness = FindNpc(Id);
		if (!Witness || !Witness->Alive || Id == Actor || Id == Target) { continue; }
		const size_t Before = Witness->Memories.size();
		Learn(*Witness, Seen);
		if (Witness->Memories.size() != Before || Before == MaxMemories) { ++Fact.Witnesses; }
	}
	Log.push_back(Fact);

	switch (What)
	{
	case Deed::Kindness: Practise(Actor, Skill::Charm, 8); break;
	case Deed::Threat: Practise(Actor, Skill::Muscle, 4); break;
	case Deed::Robbery: Practise(Actor, Skill::Sneaking, Fact.Witnesses == 0 && Target == Nobody ? 25 : 8); break;
	case Deed::Hurt: Practise(Actor, Skill::Muscle, 10); break;
	default: break;
	}
	CheckGigs(What, Actor, Target);
	return Fact.Id;
}

void Sim::Learn(Npc& Who, const Memory& What)
{
	for (const Memory& Known : Who.Memories) { if (Known.EventId == What.EventId) { return; } }
	if (Who.Memories.size() >= MaxMemories)
	{
		// Forget the mildest, oldest thing first.
		auto Weakest = std::min_element(Who.Memories.begin(), Who.Memories.end(), [](const Memory& A, const Memory& B)
		{
			if (A.What != B.What) { return A.What < B.What; }
			return A.Hour < B.Hour;
		});
		Who.Memories.erase(Weakest);
	}
	Who.Memories.push_back(What);
	Feel(Who, What);
}

void Sim::Feel(Npc& Who, const Memory& What)
{
	if (What.Actor == Nobody || What.Actor == Who.Id) { return; }
	const Opinion& Impact = DeedImpact[static_cast<int>(What.What)];
	float Weight = 1.f;
	if (What.How != Source::DoneToMe)
	{
		Weight = 0.45f;
		const auto Tie = Who.Ties.find(What.Target);
		const auto Liked = Who.Opinions.find(What.Target);
		if (Tie != Who.Ties.end()) { Weight = 0.7f + 0.5f * Who.Personality.Loyalty; }
		else if (Liked != Who.Opinions.end() && Liked->second.Trust < -40.f) { Weight = 0.1f; } // had it coming
		Weight *= What.Certainty;
		if (Who.CrewOf == What.Actor) { Weight *= 0.4f; } // crew knew what they signed up for
	}
	Opinion& View = Who.Opinions[What.Actor];
	const float Skittish = 1.4f - 0.9f * Who.Personality.Bravery;
	const float Touchy = What.What == Deed::Insult ? 0.6f + 1.2f * Who.Personality.Temper : 1.f;
	const float Charming = What.What == Deed::Kindness ? 1.f + 0.1f * SkillLevel(What.Actor, Skill::Charm) : 1.f;
	View.Trust = Clamp(View.Trust + Impact.Trust * Weight * Touchy * Charming, -100.f, 100.f);
	View.Fear = Clamp(View.Fear + Impact.Fear * Weight * (Impact.Fear > 0.f ? Skittish : 1.f), -100.f, 100.f);
	View.Respect = Clamp(View.Respect + Impact.Respect * Weight, -100.f, 100.f);
	if (What.What >= Deed::Threat)
	{
		float& Safety = Who.Needs[static_cast<int>(Need::Safety)];
		Safety = Clamp(Safety + 0.4f * Weight, 0.f, 1.f);
	}
}

bool Sim::Gossip(PersonId Teller, PersonId Listener)
{
	const Npc* From = FindNpc(Teller);
	Npc* To = FindNpc(Listener);
	if (!From || !To || Teller == Listener || !From->Alive || !To->Alive || From->Where != To->Where) { return false; }

	const Memory* Best = nullptr;
	for (const Memory& Story : From->Memories)
	{
		const bool Known = std::any_of(To->Memories.begin(), To->Memories.end(),
			[&Story](const Memory& Theirs) { return Theirs.EventId == Story.EventId; });
		if (Known || Story.Actor == Listener) { continue; }
		if (Story.Actor != Nobody && Story.Actor == From->CrewOf) { continue; } // crew do not talk about the boss
		if (Story.Certainty * RetellCertainty < 0.2f) { continue; } // too worn out to repeat
		if (!Best || Story.What > Best->What || (Story.What == Best->What && Story.Hour > Best->Hour)) { Best = &Story; }
	}
	if (!Best) { return false; }

	Memory Told = *Best;
	Told.How = Source::Heard;
	Told.ToldBy = Teller;
	Told.Certainty *= RetellCertainty;
	if (Told.Certainty < NameLostBelow && Roll() < 0.5f) { Told.Actor = Nobody; }
	Learn(*To, Told);
	return true;
}

Opinion Sim::OpinionOf(PersonId NpcId, PersonId About) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person) { return Opinion(); }
	const auto Found = Person->Opinions.find(About);
	return Found == Person->Opinions.end() ? Opinion() : Found->second;
}

bool Sim::IsHotLead(const Memory& Known, PersonId About) const
{
	// Cops need a fresh, solid lead, not a third-hand story.
	return Known.Actor == About && Known.What >= Deed::Robbery && Known.Certainty >= 0.6f && Clock - Known.Hour < 48;
}

Reaction Sim::ReactTo(PersonId NpcId, PersonId About) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive) { return Reaction::Normal; }
	if (Person->Job == Role::Cop)
	{
		for (const Memory& Known : Person->Memories)
		{
			if (IsHotLead(Known, About)) { return Reaction::Arrest; }
		}
	}
	const Opinion View = OpinionOf(NpcId, About);
	if (View.Trust <= -50.f && Person->Personality.Bravery > 0.6f && Person->Personality.Temper > 0.5f) { return Reaction::Fight; }
	if (View.Fear >= 30.f) { return Reaction::Flee; }
	if (View.Trust <= -20.f) { return Reaction::Refuse; }
	if (View.Trust >= 25.f) { return Reaction::Friendly; }
	return Reaction::Normal;
}

bool Sim::Travel(PersonId NpcId, Place To)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || !Person->Alive || Person->Where == To) { return false; }
	Person->Where = To;
	return true;
}

void Sim::AdvanceHour()
{
	++Clock;
	const int HourOfDay = Clock % 24;
	for (Npc& Person : People)
	{
		if (!Person.Alive) { continue; }
		float* Needs = Person.Needs;
		const int MoneyNeed = static_cast<int>(Need::Money), SafetyNeed = static_cast<int>(Need::Safety);
		const int FoodNeed = static_cast<int>(Need::Food), CompanyNeed = static_cast<int>(Need::Company);
		Needs[MoneyNeed] = Clamp(Needs[MoneyNeed] + 0.02f, 0.f, 1.f);
		Needs[FoodNeed] = Clamp(Needs[FoodNeed] + 0.08f, 0.f, 1.f);
		Needs[CompanyNeed] = Clamp(Needs[CompanyNeed] + 0.04f, 0.f, 1.f);
		Needs[SafetyNeed] = Clamp(Needs[SafetyNeed] - 0.03f, 0.f, 1.f);

		const int Worst = static_cast<int>(std::max_element(Needs, Needs + static_cast<int>(Need::Count)) - Needs);
		if (Needs[Worst] < 0.5f)
		{
			Person.GoalProgress = Clamp(Person.GoalProgress + 0.01f, 0.f, 1.f); // life is fine: chase the dream
		}
		else if (Worst == FoodNeed) { Needs[FoodNeed] = 0.f; Needs[MoneyNeed] = Clamp(Needs[MoneyNeed] + 0.05f, 0.f, 1.f); }
		else if (Worst == MoneyNeed) { Needs[MoneyNeed] -= 0.2f; }
		else if (Worst == CompanyNeed)
		{
			// Lonely off-duty people head to the motel bar in the evening. That is how news leaves the city.
			if (Person.Job != Role::Cop && Person.Where == Place::City && HourOfDay >= 18) { Person.Where = Place::Motel; }
			Needs[CompanyNeed] -= 0.4f;
		}
		else if (Person.Job != Role::Cop && Person.Where == Place::City && Needs[SafetyNeed] > 0.7f && Roll() < 0.3f)
		{
			Person.Where = Place::Motel; // laying low
		}
		if (HourOfDay == 7 && Person.Where == Place::Motel && Needs[SafetyNeed] < 0.6f) { Person.Where = Place::City; }
	}

	// A few chats per map each hour, so news spreads over days rather than instantly.
	for (int Map = 0; Map < static_cast<int>(Place::Count); ++Map)
	{
		std::vector<PersonId> Here;
		for (const Npc& Person : People) { if (Person.Alive && static_cast<int>(Person.Where) == Map) { Here.push_back(Person.Id); } }
		if (Here.size() < 2) { continue; }
		const int Count = static_cast<int>(Here.size());
		for (int Chat = 0; Chat < 1 + Count / 5; ++Chat)
		{
			const int A = std::min(Count - 1, static_cast<int>(Roll() * Count));
			const int B = std::min(Count - 1, static_cast<int>(Roll() * Count));
			Gossip(Here[A], Here[B]);
		}
	}
	for (Player& Human : Humans) { if (Human.JailHours > 0) { --Human.JailHours; } }
	UpdateGigs();
	UpdateCrew();
}

bool Sim::Direct(WorldEvent& Out)
{
	// A dream come true changes that person, whatever else is going on.
	for (Npc& Person : People)
	{
		if (!Person.Alive || Person.GoalDone || Person.GoalNews.empty() || Person.GoalProgress < 1.f) { continue; }
		Person.GoalDone = true;
		Person.GoalProgress = 0.f;
		Person.Goal = Person.NextGoal;
		Person.Job = Person.NextJob;
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::GoalReached;
		Out.Who = Person.Id;
		Out.Where = Person.Where;
		Out.Text = Person.GoalNews;
		return true;
	}
	if (Clock - LastDirectedHour < 6) { return false; }

	// Revenge: someone close to a victim, who really knows who did it, and has the nerve.
	for (const TruthEvent& Fact : Log)
	{
		if (Fact.Id <= LastDirectedEvent || Fact.What < Deed::Hurt) { continue; }
		for (const Npc& Person : People)
		{
			if (!Person.Alive || !Person.Ties.count(Fact.Target) || Person.Id == Fact.Actor || Person.Personality.Bravery < 0.5f) { continue; }
			for (const Memory& Known : Person.Memories)
			{
				if (Known.EventId != Fact.Id || Known.Actor == Nobody) { continue; }
				LastDirectedEvent = Fact.Id;
				LastDirectedHour = Clock;
				Out.What = WorldEvent::Kind::Revenge;
				Out.Who = Person.Id;
				Out.Against = Known.Actor;
				Out.Where = Person.Where;
				Out.Text = Person.Name + " wants payback for what happened to " + NameOf(Fact.Target) + ".";
				return true;
			}
		}
	}

	int Heat = 0;
	for (const TruthEvent& Fact : Log)
	{
		if (Fact.What >= Deed::Robbery && Fact.Where == Place::City && Clock - Fact.Hour <= 24) { Heat += Fact.What == Deed::Kill ? 3 : 1; }
	}
	if (Heat >= 3)
	{
		LastDirectedHour = Clock;
		Out = WorldEvent();
		Out.What = WorldEvent::Kind::Crackdown;
		Out.Where = Place::City;
		Out.Text = "Extra cops are on the streets.";
		return true;
	}
	if (Heat == 0 && Clock - LastDirectedHour >= 24)
	{
		for (const Npc& Person : People)
		{
			if (!Person.Alive || Person.Job != Role::Gangster) { continue; }
			LastDirectedHour = Clock;
			Out = WorldEvent();
			Out.What = WorldEvent::Kind::JobOffer;
			Out.Who = Person.Id;
			Out.Where = Person.Where;
			Out.Text = Person.Name + " has a job for someone who can keep quiet.";
			return true;
		}
	}
	return false;
}

int Sim::PickUpLoot(PersonId PlayerId, int Value)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human || Value <= 0) { return 0; }
	int Helpers = 0;
	for (const Npc& Person : People) { if (Person.Alive && Person.CrewOf == PlayerId && Person.Where == Place::City) { ++Helpers; } }
	const int Amount = Value + Value * Helpers / 5;
	Human->Carried += Amount;
	return Amount;
}
int Sim::Extract(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	const int Amount = Human->Carried;
	Human->Stashed += Amount;
	Human->Carried = 0;
	return Amount;
}
int Sim::LoseCarried(PersonId PlayerId)
{
	Player* Human = FindPlayer(PlayerId);
	if (!Human) { return 0; }
	const int Amount = Human->Carried;
	Human->Carried = 0;
	return Amount;
}
int Sim::Arrest(PersonId PlayerId, int Hours)
{
	const int Amount = LoseCarried(PlayerId);
	if (Player* Human = FindPlayer(PlayerId)) { Human->JailHours = std::max(0, Hours); }
	// The case is closed: cops stop chasing for crimes already paid for.
	for (Npc& Person : People)
	{
		if (Person.Job != Role::Cop) { continue; }
		for (Memory& Known : Person.Memories) { if (Known.Actor == PlayerId) { Known.Certainty = std::min(Known.Certainty, 0.5f); } }
	}
	return Amount;
}

std::string Sim::Save() const
{
	std::string Out = "TOWN\t2\t" + Num(NextId) + "\t" + Num(Clock) + "\t" + Num(LastDirectedEvent) + "\t" + Num(LastDirectedHour) + "\t" + std::to_string(RandomState) + "\t" + Num(NextGigId) + "\n";
	for (const Player& P : Humans)
	{
		Out += "PLAYER\t" + Num(P.Id) + "\t" + Clean(P.Name) + "\t" + Num(P.Carried) + "\t" + Num(P.Stashed) + "\t" + Num(P.JailHours);
		for (int Amount : P.Practice) { Out += "\t" + Num(Amount); }
		Out += "\n";
		for (const auto& Known : P.Secrets) { Out += "SECRET\t" + Num(Known.first) + "\t" + Num(Known.second ? 1 : 0) + "\n"; }
	}
	for (const Npc& N : People)
	{
		Out += "NPC\t" + Num(N.Id) + "\t" + Clean(N.Name) + "\t" + Num(static_cast<int>(N.Job)) + "\t" + Num(static_cast<int>(N.Where)) + "\t" + Num(N.Alive ? 1 : 0)
			+ "\t" + Num(N.Personality.Bravery) + "\t" + Num(N.Personality.Temper) + "\t" + Num(N.Personality.Loyalty) + "\t" + Num(N.Personality.Honesty)
			+ "\t" + Clean(N.Likes) + "\t" + Clean(N.Dislikes) + "\t" + Clean(N.Goal) + "\t" + Num(N.GoalProgress);
		for (float Level : N.Needs) { Out += "\t" + Num(Level); }
		Out += "\n";
		Out += "STORY\t" + Clean(N.Backstory) + "\t" + Clean(N.Secret) + "\t" + Num(N.SecretWorth) + "\t" + Clean(N.Voice) + "\t" + Clean(N.GoalNews) + "\t" + Clean(N.NextGoal)
			+ "\t" + Num(static_cast<int>(N.NextJob)) + "\t" + Num(N.GoalDone ? 1 : 0) + "\t" + Num(N.CrewOf) + "\n";
		for (const auto& Line : N.Lines) { Out += "LINE\t" + Num(static_cast<int>(Line.first)) + "\t" + Clean(Line.second) + "\n"; }
		for (const Gig& J : N.Work) { Out += "WORK\t" + PackGig(J) + "\n"; }
		for (const auto& Tie : N.Ties) { Out += "TIE\t" + Num(Tie.first) + "\t" + Clean(Tie.second) + "\n"; }
		for (const auto& View : N.Opinions)
		{
			Out += "OPINION\t" + Num(View.first) + "\t" + Num(View.second.Trust) + "\t" + Num(View.second.Fear) + "\t" + Num(View.second.Respect) + "\n";
		}
		for (const Memory& M : N.Memories)
		{
			Out += "MEMORY\t" + Num(M.EventId) + "\t" + Num(static_cast<int>(M.What)) + "\t" + Num(M.Actor) + "\t" + Num(M.Target) + "\t" + Num(static_cast<int>(M.Where))
				+ "\t" + Num(M.Hour) + "\t" + Num(static_cast<int>(M.How)) + "\t" + Num(M.ToldBy) + "\t" + Num(M.Certainty) + "\n";
		}
	}
	for (const TruthEvent& T : Log)
	{
		Out += "TRUTH\t" + Num(T.Id) + "\t" + Num(static_cast<int>(T.What)) + "\t" + Num(T.Actor) + "\t" + Num(T.Target) + "\t" + Num(static_cast<int>(T.Where)) + "\t" + Num(T.Hour) + "\t" + Num(T.Witnesses) + "\n";
	}
	for (const Gig& J : OpenGigs) { Out += "JOB\t" + PackGig(J) + "\n"; }
	return Out + "END\n";
}

bool Sim::Load(const std::string& Text)
{
	Sim Fresh;
	bool Started = false, Finished = false;
	for (const std::string& Line : Split(Text, '\n'))
	{
		if (Line.empty()) { continue; }
		const std::vector<std::string> F = Split(Line, '\t');
		const std::string& Kind = F[0];
		if (Kind == "TOWN" && F.size() == 8 && F[1] == "2")
		{
			Started = true;
			Fresh.NextId = Int(F[2]); Fresh.Clock = Int(F[3]); Fresh.LastDirectedEvent = Int(F[4]); Fresh.LastDirectedHour = Int(F[5]);
			Fresh.RandomState = std::strtoull(F[6].c_str(), nullptr, 10);
			Fresh.NextGigId = Int(F[7]);
		}
		else if (!Started) { return false; }
		else if (Kind == "PLAYER" && F.size() == 6 + static_cast<size_t>(Skill::Count))
		{
			Player P;
			P.Id = Int(F[1]); P.Name = F[2]; P.Carried = Int(F[3]); P.Stashed = Int(F[4]); P.JailHours = Int(F[5]);
			for (int Index = 0; Index < static_cast<int>(Skill::Count); ++Index) { P.Practice[Index] = Int(F[6 + Index]); }
			Fresh.Humans.push_back(P);
		}
		else if (Kind == "SECRET" && F.size() == 3 && !Fresh.Humans.empty()) { Fresh.Humans.back().Secrets[Int(F[1])] = F[2] == "1"; }
		else if (Kind == "STORY" && F.size() == 10 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[7]), static_cast<int>(Role::Count))) { return false; }
			Npc& N = Fresh.People.back();
			N.Backstory = F[1]; N.Secret = F[2]; N.SecretWorth = Int(F[3]); N.Voice = F[4]; N.GoalNews = F[5]; N.NextGoal = F[6];
			N.NextJob = static_cast<Role>(Int(F[7])); N.GoalDone = F[8] == "1"; N.CrewOf = Int(F[9]);
		}
		else if (Kind == "LINE" && F.size() == 3 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[1]), static_cast<int>(Reaction::Count))) { return false; }
			Fresh.People.back().Lines[static_cast<Reaction>(Int(F[1]))] = F[2];
		}
		else if (Kind == "WORK" || Kind == "JOB")
		{
			Gig Read;
			if (!UnpackGig(F, Read) || (Kind == "WORK" && Fresh.People.empty())) { return false; }
			(Kind == "WORK" ? Fresh.People.back().Work : Fresh.OpenGigs).push_back(Read);
		}
		else if (Kind == "NPC" && F.size() == 18)
		{
			if (!InRange(Int(F[3]), static_cast<int>(Role::Count)) || !InRange(Int(F[4]), static_cast<int>(Place::Count))) { return false; }
			Npc N;
			N.Id = Int(F[1]); N.Name = F[2]; N.Job = static_cast<Role>(Int(F[3])); N.Where = static_cast<Place>(Int(F[4])); N.Alive = F[5] == "1";
			N.Personality.Bravery = Real(F[6]); N.Personality.Temper = Real(F[7]); N.Personality.Loyalty = Real(F[8]); N.Personality.Honesty = Real(F[9]);
			N.Likes = F[10]; N.Dislikes = F[11]; N.Goal = F[12]; N.GoalProgress = Real(F[13]);
			for (int Index = 0; Index < static_cast<int>(Need::Count); ++Index) { N.Needs[Index] = Real(F[14 + Index]); }
			Fresh.People.push_back(N);
		}
		else if (Kind == "TIE" && F.size() == 3 && !Fresh.People.empty()) { Fresh.People.back().Ties[Int(F[1])] = F[2]; }
		else if (Kind == "OPINION" && F.size() == 5 && !Fresh.People.empty())
		{
			Opinion& View = Fresh.People.back().Opinions[Int(F[1])];
			View.Trust = Real(F[2]); View.Fear = Real(F[3]); View.Respect = Real(F[4]);
		}
		else if (Kind == "MEMORY" && F.size() == 10 && !Fresh.People.empty())
		{
			if (!InRange(Int(F[2]), static_cast<int>(Deed::Count)) || !InRange(Int(F[5]), static_cast<int>(Place::Count)) || !InRange(Int(F[7]), 3)) { return false; }
			Memory M;
			M.EventId = Int(F[1]); M.What = static_cast<Deed>(Int(F[2])); M.Actor = Int(F[3]); M.Target = Int(F[4]); M.Where = static_cast<Place>(Int(F[5]));
			M.Hour = Int(F[6]); M.How = static_cast<Source>(Int(F[7])); M.ToldBy = Int(F[8]); M.Certainty = Real(F[9]);
			Fresh.People.back().Memories.push_back(M);
		}
		else if (Kind == "TRUTH" && F.size() == 8)
		{
			if (!InRange(Int(F[2]), static_cast<int>(Deed::Count)) || !InRange(Int(F[5]), static_cast<int>(Place::Count))) { return false; }
			TruthEvent T;
			T.Id = Int(F[1]); T.What = static_cast<Deed>(Int(F[2])); T.Actor = Int(F[3]); T.Target = Int(F[4]); T.Where = static_cast<Place>(Int(F[5])); T.Hour = Int(F[6]); T.Witnesses = Int(F[7]);
			Fresh.Log.push_back(T);
		}
		else if (Kind == "END") { Finished = true; }
		else { return false; }
	}
	if (!Started || !Finished) { return false; }
	*this = Fresh;
	return true;
}
}
