// The late-game story. The government goes to war again and taxes the town for it, people get angry and march, somebody says revolution,
// and federal troops come. You can stand with the town, work for the troops, broker a truce, or keep your head down.
// It moves on by itself, so nobody is stuck waiting. What players do speeds it up, slows it down and decides how it ends.
//
// Who the anger is aimed at: decisions, and the made-up officials who took money for them. No person or official here is real,
// people in town argue both sides of the war, and nobody blames a people or a religion for it. Keep it that way when you add lines.
#include "TownSim.h"
#include "TownDice.h"
#include "TownPool.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int UnrestDay = 10;       // when the news turns bad
constexpr int StageDays = 5;       // the least time each stage lasts
constexpr int DailyAnger = 2;
constexpr int AngerFor[] = {0, 30, 55, 80}; // to leave each stage
constexpr int CalmAnger = 15;      // low enough for the committee to give up
constexpr int WornOutDays = 21;    // of troops in town before both sides give up
constexpr int MartialDays = 7;     // they stay on after winning
constexpr int CalmDays = 28;       // before it can all start again
constexpr int Troopers = 7;        // the captain and six more
constexpr int GatherHours = 3;     // how long before a push you can take your place
constexpr int BoardsEach = 4;
constexpr int AllFiles = 3;
constexpr int HushMoney = 3000;
constexpr int FirmStand = 25;         // a stand people act on
constexpr int MarchFrom = 17, MarchTo = 19; // after work, on 5th Avenue
constexpr int LibraryWork = 1;
constexpr int PoliceHouse = 6;


const char* const FileTexts[AllFiles] = {
	"A bill for artillery shells that nobody ever received, paid twice. The company is a year old and has no factory.",
	"The company belongs to Defense Secretary Conrad Vail's brother-in-law, and Senator Dana Strand owns a third of it. The shares changed hands a week before the vote for the war.",
	"A list of the dead, stamped HOLD UNTIL AFTER THE VOTE. Two of the names are from this town."};

// What's in the paper every other morning, until the next stage.
const std::vector<const char*>& NewsOf(UnrestStage What)
{
	static const std::vector<const char*> Grumbling = {
		"The paper adds up what the war costs in a day: enough to pave every road in the county. A share of it is aid to Israel.",
		"Congress sends another $30 billion overseas. The same week, the county lets two road crews go.",
		"Defense Secretary Conrad Vail says it will be over by winter. He said that about the last war too.",
		"Two families in town get a visit from officers in dress uniform. The flag at the courthouse is at half-mast."};
	static const std::vector<const char*> Protests = {
		"Forty boxes of government records turn up at the library by mistake. Washington would like them back before anybody reads them.",
		"Senator Dana Strand calls the marchers a few loud people in a small town. The next march is twice as big.",
		"A reporter asks who owns the company that sells the army its shells. Secretary Vail ends the interview.",
		"The war tax goes up again."};
	static const std::vector<const char*> Talk = {
		"The county stops sending the war tax to Washington. Washington calls it a revolt.",
		"Boards and sandbags are stacked along 5th Avenue, just in case.",
		"Somebody saw army trucks on the highway south of town. Nobody will say where they're going."};
	static const std::vector<const char*> Occupied = {
		"Senator Strand says the town asked for the troops. Nobody can find who did.",
		"Two more towns in the state have stopped paying the war tax.",
		"A soldier is seen helping an old man carry his groceries home. Both sides are annoyed about it."};
	static const std::vector<const char*> None;
	return What == UnrestStage::Grumbling ? Grumbling : What == UnrestStage::Protests ? Protests : What == UnrestStage::RevoltTalk ? Talk : What == UnrestStage::Occupied ? Occupied : None;
}

const char* NameOfPost(int Post) { return PostPlaces()[static_cast<size_t>(Post)].Name; }
std::string PaidOut(int Amount) { return "$" + std::to_string(Amount); }
int ToHundred(int Value) { return std::max(0, std::min(100, Value)); }
std::string OnClock(int Hour) { const int Of = Hour % 24, Shown = Of % 12 == 0 ? 12 : Of % 12; return std::to_string(Shown) + (Of < 12 ? " AM" : " PM"); }
std::string Uppered(std::string Text) { if (!Text.empty() && Text[0] >= 'a' && Text[0] <= 'z') { Text[0] = static_cast<char>(Text[0] - 'a' + 'A'); } return Text; }
bool IsInTown(const Npc& Person) { return IsAround(Person) && Person.HeldBy == Nobody && (Person.Where == Place::City || Person.Where == Place::Motel); }
bool HasPart(const Npc& Person) { return IsInTown(Person) && (Person.Job == Role::Civilian || Person.Job == Role::Clerk || Person.Job == Role::Gangster); }
const char* const CaptainName = "Captain Stroud";
}

const std::vector<PostPlace>& PostPlaces()
{
	// Saved by number. Each stands across a real street, close to the workplace that suffers when the troops hold it.
	static const std::vector<PostPlace> List = {{"5th Avenue", 0, 3000.f, -490.f, 0.f, 1100.f}, {"the courthouse", 2, -2198.f, -38920.f, 90.f, 800.f}, {"the hospital road", 3, 122376.f, -14870.f, 111.7f, 1100.f}, {"the mill road", 13, -14918.f, -174812.f, 95.5f, 760.f}};
	return List;
}

int Sim::PostWork(int Post) { return PostPlaces()[static_cast<size_t>(Post)].Work; }

int Sim::PostAt(const Nearby& Here)
{
	if (Here.Post >= 0 && Here.Post < PostCount) { return Here.Post; }
	for (int Post = 0; Post < PostCount; ++Post)
	{
		const Workplace& At = Workplaces()[static_cast<size_t>(Sim::PostWork(Post))];
		if (Here.Work >= 0 && Here.Work < static_cast<int>(Workplaces().size()) && Workplaces()[static_cast<size_t>(Here.Work)].X == At.X && Workplaces()[static_cast<size_t>(Here.Work)].Y == At.Y) { return Post; }
		if (Here.Court && Post == 1) { return Post; }
	}
	return -1;
}

int Sim::PostState(int Post) const
{
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	if (Post < 0 || Post >= PostCount || Now < UnrestStage::RevoltTalk) { return -1; }
	if (Trouble.Taken & (1 << Post)) { return HeldPost; }
	return Now <= UnrestStage::Occupied && Trouble.Works[Post] > 0 ? Trouble.Works[Post] : -1;
}

int Sim::GuardPost(PersonId NpcId) const
{
	std::vector<int> Posts;
	for (int Post = 0; Post < PostCount; ++Post) { if (Trouble.Taken & (1 << Post)) { Posts.push_back(Post); } }
	const Npc* Person = FindNpc(NpcId);
	return Posts.empty() || !Person || Person->Name == CaptainName ? -1 : Posts[static_cast<size_t>(NpcId) % Posts.size()];
}

void Sim::SkipToUnrest(UnrestStage To)
{
	if (To <= UnrestStage::Quiet || To >= UnrestStage::Count) { return; }
	const int Anger[] = {0, 8, 30, 55, 80, 0, 0, 30};
	Trouble.Anger = Anger[static_cast<int>(To)];
	if (To >= UnrestStage::Won) { TroopsLeave(); }
	if (To == UnrestStage::RevoltTalk) { for (int& Works : Trouble.Works) { Works = 80; } } // so there is something to see
	if (To == UnrestStage::Lost) { TroopsArrive(); Trouble.Taken = (1 << PostCount) - 1; }
	SetUnrest(To);
}

// Where people stand. Everybody has their own reasons, and the anger in town, what happens to their family, and you can move them.

int Sim::StandOf(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person || Trouble.Stage == static_cast<int>(UnrestStage::Quiet)) { return 0; }
	if (Person->Job == Role::Soldier) { return -100; }
	static const std::pair<Quirk, int> Leans[] = {{Quirk::HatesPolice, 30}, {Quirk::PennyPincher, 15}, {Quirk::Fearless, 12}, {Quirk::Stubborn, 10}, {Quirk::Hothead, 10}, {Quirk::HoldsGrudges, 8}, {Quirk::SoftHeart, 6}, {Quirk::HardWorker, 5},
		{Quirk::ByTheBook, -28}, {Quirk::Snob, -18}, {Quirk::Worrier, -14}, {Quirk::Timid, -10}, {Quirk::Easygoing, -8}, {Quirk::TakesItEasy, -6}, {Quirk::BigSpender, -5}};
	int Out = Trouble.Anger * 6 / 10 - 20 + static_cast<int>(Luck::Scramble(NpcId, 0, 900u) % 51u) - 25;
	for (const auto& Next : Leans) { if (HasQuirk(*Person, Next.first)) { Out += Next.second; } }
	if (Person->Job == Role::Cop || Person->Job == Role::Guard) { Out -= 35; }
	if (Trouble.Leaked == 1) { Out += 12; }
	const auto Moved = Sway.find(NpcId);
	if (Moved != Sway.end()) { Out += Moved->second; }
	return std::max(-100, std::min(100, Out));
}

int Sim::BackersOf(bool bTown) const
{
	return static_cast<int>(std::count_if(People.begin(), People.end(), [&](const Npc& Person) { return HasPart(Person) && (bTown ? StandOf(Person.Id) >= FirmStand : StandOf(Person.Id) <= -FirmStand); }));
}

int Sim::WarTax() const
{
	static const int Rates[] = {0, 4, 6, 8, 12, 0, 3, 12};
	static_assert(sizeof(Rates) / sizeof(Rates[0]) == static_cast<size_t>(UnrestStage::Count), "one rate for every stage");
	return Trouble.Stage == static_cast<int>(UnrestStage::Lost) && Clock - Trouble.Since > 14 * 24 ? 5 : Rates[Trouble.Stage];
}

bool Sim::IsCurfewAt(int Hour) const
{
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	const bool bTroops = Now == UnrestStage::Occupied || (Now == UnrestStage::Lost && Hour - Trouble.Since < MartialDays * 24);
	return bTroops && Hour >= Trouble.Since && (Hour % 24 >= 22 || Hour % 24 < 5);
}

// Soldiers stand guard, people who are angry enough march after work, and at curfew everybody goes home. Whoever has a job at night keeps it.
void Sim::UnrestPlan(const Npc& Person, int Hour, Plan& Now) const
{
	const UnrestStage Stage = static_cast<UnrestStage>(Trouble.Stage);
	const auto Set = [&Now](Doing What, Site At) { Now = Plan(); Now.What = What; Now.At = At; };
	if (Now.What == Doing::Held) { return; }
	if (Person.Job == Role::Soldier) { Set(Doing::Guarding, Site::Elsewhere); return; }
	if (Stage == UnrestStage::Quiet) { return; }
	const bool bAtHome = Now.What == Doing::AtHome;
	const bool bOutside = Now.What == Doing::Eating || Now.What == Doing::Shopping || Now.What == Doing::Drinking || Now.What == Doing::HavingFun || Now.What == Doing::Reading || Now.What == Doing::Errand || Now.What == Doing::Praying || Now.What == Doing::Strolling || Now.What == Doing::Sitting;
	if (bOutside && !IsLaw(Person) && IsCurfewAt(Hour))
	{
		if (Person.Lodger) { Set(Doing::AtHome, Site::Motel); }
		else if (Person.House >= 0) { Set(Doing::AtHome, Site::Home); }
		return;
	}
	const bool bMarches = Stage >= UnrestStage::Protests && Stage <= UnrestStage::Occupied && Hour >= Trouble.Since && Hour % 24 >= MarchFrom && Hour % 24 < MarchTo;
	if (bMarches && (bOutside || bAtHome) && HasPart(Person) && WalksDowntown(Person) && StandOf(Person.Id) >= (Stage == UnrestStage::Occupied ? 40 : FirmStand)) { Set(Doing::Marching, Site::Street); }
}

void Sim::Rile(int Amount) { Trouble.Anger = ToHundred(Trouble.Anger + Amount); }
void Sim::Announce(const std::string& Text) { for (const Player& Human : Humans) { Tell(Human.Id, Text); } }
void Sim::SwayKin(PersonId NpcId, int Amount)
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person) { return; }
	for (const auto& Tie : Person->Ties) { const Npc* Close = FindNpc(Tie.first); if (Close && Close->Alive) { int& Now = Sway[Tie.first]; Now = std::max(-60, std::min(60, Now + Amount)); } }
}

// The story

void Sim::SetUnrest(UnrestStage To)
{
	Trouble.Stage = static_cast<int>(To);
	Trouble.Since = Clock;
	Trouble.Told = 0;
	switch (To)
	{
	case UnrestStage::Grumbling:
		Trouble.Anger = std::max(Trouble.Anger, 8);
		Announce("The country is at war again, this time alongside Israel. It's the fourth war in ten years, and nobody in town remembers being asked. From today a war tax comes out of every paycheck.");
		return;
	case UnrestStage::Protests:
		Announce("A few hundred people stand in front of the courthouse with signs. BRING THEM HOME. NOT ONE MORE DOLLAR. Across the street some of their neighbors shout back that you don't walk out on an ally.");
		return;
	case UnrestStage::RevoltTalk:
		Announce("A town committee meets in the back of a shop, and somebody finally says it out loud: revolution. If Washington won't listen, the town can run itself. Not everybody in the room claps.");
		return;
	case UnrestStage::Occupied: TroopsArrive(); return;
	default: break;
	}
	// It's over, one way or another.
	const bool bFell = To == UnrestStage::Lost;
	Announce(To == UnrestStage::Won ? "The trucks turn around. The troops are leaving, the war tax is gone, and everybody they locked up goes home. Somebody rings a church bell until the rope breaks."
		: bFell ? "The troops hold every street. The committee is finished, the curfew stays for another week, and the war tax goes up."
		: Trouble.Strength == 0 ? "The committee meets one last time and votes to stand down. The county sends a delegation to Washington instead, and comes back with a smaller war tax. The troops never come."
		: "It's over, on paper. The troops pull out, nobody goes to prison for it, and the town pays a smaller war tax until there's a vote.");
	Trouble.PushAt = -1;
	Trouble.Defense = 0;
	Trouble.Anger = bFell ? 30 : 0;
	if (!bFell) { Trouble.Taken = 0; TroopsLeave(); }
	for (Player& Human : Humans)
	{
		const Side Of = static_cast<Side>(Human.Part.Side);
		Felt(Human, bFell ? Moment::TownFell : Moment::TownStood);
		Human.Part.Side = static_cast<int>(Side::None);
		for (Npc& Person : People)
		{
			if (!HasPart(Person) || !HasMet(Human.Id, Person.Id)) { continue; }
			const int Stand = StandOf(Person.Id);
			if (Of == Side::Town && Stand > -FirmStand) { Shift(Person, Human.Id, bFell ? 4.f : 8.f, 0.f, bFell ? 6.f : 12.f); }
			if (Of == Side::Troops && Stand > -FirmStand) { Shift(Person, Human.Id, To == UnrestStage::Won ? -25.f : -12.f, 0.f, -10.f); }
		}
		if (Of == Side::Town && To == UnrestStage::Won)
		{
			const int Thanks = 200 + 150 * Human.Part.Stood;
			Earn(Human, Thanks, true);
			Tell(Human.Id, "The town passes a hat around for the people who stood in the street. Your share is " + PaidOut(Thanks) + ".");
		}
		if (Of == Side::Troops && bFell) { Earn(Human, 800, true); Tell(Human.Id, "The captain shakes your hand and hands you an envelope with $800. Nobody else in the street looks at you."); }
		if (bFell) { continue; }
		// Nobody answers for it in court any more.
		Human.Part.Marked = 0;
		const size_t Before = Human.Charges.size();
		if (Human.Stage == static_cast<int>(CourtStage::None)) { continue; }
		Human.Charges.erase(std::remove_if(Human.Charges.begin(), Human.Charges.end(), [](const Charge& Of2) { return Of2.What == Crime::CivilDisorder; }), Human.Charges.end());
		if (Human.Charges.size() == Before) { continue; }
		Tell(Human.Id, "The charge of civil disorder against you is dropped.");
		if (Human.Charges.empty()) { CloseCase(Human, false); }
		else if (Human.Stage == static_cast<int>(CourtStage::Offer)) { HoldHearing(Human); } // the offer was for something else
	}
}

void Sim::TroopsArrive()
{
	Announce("Federal troops roll into town before dawn. There's a curfew from ten at night until five, and a notice on every door: turn in the committee, or they'll take the streets one at a time.");
	Trouble.Strength = Trouble.Leaked == 1 ? 68 : 80;
	Trouble.Taken = Trouble.Held = Trouble.Defense = 0;
	Trouble.PushAt = static_cast<int>(Roll() * PostCount) % PostCount;
	Trouble.NextPush = (Clock / 24 + 3) * 24 + 8 + static_cast<int>(Roll() * 12.f);
	for (int& Works : Trouble.Works) { Works = std::max(Works, Trouble.Anger / 4); } // people have been busy
	int Here = 0;
	for (Npc& Person : People) { if (Person.Alive && Person.Job == Role::Soldier) { Person.Where = Place::City; ++Here; } }
	static const char* const Roads[] = {" signed up for the college money and got sent to a town that looks a lot like home.", " did two tours overseas and thought the next order would be to go home.", " grew up on a farm two states over and says the cows here look well kept.",
		" believes in the job, and says so to anybody who asks.", " has a brother on a barricade in another town.", " was one week from getting out when the order came."};
	static const char* const Hidden[] = {" has been loading blanks.", " wrote to a newspaper about what the shells really cost, and is waiting to be found out.", " fell asleep on watch once, and somebody got hurt.", " tore up two of the names on the arrest list.",
		" sells army diesel to a farmer out on the county road.", " hasn't fired a shot in four years of service, and lets people think otherwise."};
	for (; Here < Troopers; ++Here)
	{
		const bool bCaptain = std::none_of(People.begin(), People.end(), [](const Npc& Person) { return Person.Alive && Person.Job == Role::Soldier && Person.Name == CaptainName; });
		Mold From;
		From.Seed = Luck::Scramble(NextId, Clock, 910u);
		From.Job = Role::Soldier;
		From.Youngest = bCaptain ? 38 : 21;
		From.Oldest = bCaptain ? 46 : 34;
		if (bCaptain) { From.Woman = 1; From.Family = "Stroud"; }
		Npc Person = RollNew(From);
		const std::string Family = Person.Name.substr(Person.Name.rfind(' ') + 1);
		Person.Name = bCaptain ? std::string(CaptainName) : (Here % 3 == 0 ? "Sergeant " : "Specialist ") + Family;
		Person.NextJob = Role::Soldier;
		Person.Aim = -1;
		Person.Goal = "go home";
		Person.GoalNews.clear();
		Person.GoalProgress = 0.f;
		Person.Sells = Person.Uses = -1;
		Person.Backstory = Family + (bCaptain ? " has pulled people out of two floods and a war, and never had to point a rifle at a grocery store before this." : Roads[Here % 6]);
		Person.Secret = Family + (bCaptain ? " has written the same letter of resignation three times and never sent it." : Hidden[Here % 6]);
		Person.SecretWorth = bCaptain ? 300 : 120;
		Person.Looks.Muscle = std::max(52, Person.Looks.Muscle);
		Person.Looks.Fat = std::min(40, Person.Looks.Fat);
		Person.Lines[Reaction::Normal] = bCaptain ? "I'd rather talk than do it the other way. Most people don't take me up on it." : "Papers, please. Then you can go.";
		Person.Lines[Reaction::Arrest] = "On the ground. Now.";
		AddNpc(Person);
	}
}

void Sim::TroopsLeave()
{
	for (Npc& Person : People) { if (Person.Job == Role::Soldier) { Person.Where = Place::Away; } }
	for (auto& Next : Detained) { Next.second = Clock; }
	Trouble.Strength = 0;
}

void Sim::Detain(PersonId NpcId, int Hours)
{
	Npc* Person = FindNpc(NpcId);
	if (!Person || !HasPart(*Person)) { return; }
	Person->Where = Place::Jail;
	Person->Wants = Wish();
	Detained[NpcId] = Clock + Hours;
	SwayKin(NpcId, 15);
}

// The troops try to take one post. Barricades, how many people came out, and any players who stood there decide it.
void Sim::Push()
{
	const int Post = Trouble.PushAt;
	const std::string Name = NameOfPost(Post);
	const float Backers = static_cast<float>(BackersOf(true)), Against = static_cast<float>(BackersOf(false));
	const float Town = 0.3f * static_cast<float>(Trouble.Works[Post]) + 30.f * Backers / (Backers + Against + 3.f) + static_cast<float>(std::min(60, Trouble.Defense)) + 20.f * Roll();
	const float Troops = 0.55f * static_cast<float>(Trouble.Strength) + 22.f + 20.f * Roll();
	const bool bHeld = Town >= Troops;

	// People get hurt on both sides. Whoever finds them first can help.
	std::vector<PersonId> Out;
	for (const Npc& Person : People) { if (HasPart(Person) && !IsOut(Person.Id) && StandOf(Person.Id) >= FirmStand && Person.Where == Place::City) { Out.push_back(Person.Id); } }
	std::string Hurt;
	const int Wounded = static_cast<int>(Roll() * (bHeld ? 2.f : 3.f)) + 1;
	for (int Index = 0; Index < Wounded && !Out.empty(); ++Index)
	{
		const size_t At = std::min(Out.size() - 1, static_cast<size_t>(Roll() * static_cast<float>(Out.size())));
		Hit Blow;
		Blow.Where = PartByChance(Roll());
		Blow.Kind = Roll() < 0.4f ? HitKind::Bullet : HitKind::Blunt;
		Blow.Force = (Blow.Kind == HitKind::Bullet ? 50.f : 30.f) + 40.f * Roll();
		Injure(Out[At], Blow);
		SwayKin(Out[At], 20);
		Hurt += (Hurt.empty() ? "" : " and ") + NameOf(Out[At]);
		Out.erase(Out.begin() + static_cast<std::ptrdiff_t>(At));
		if (Index == 1) { break; } // the paper names two at most
	}
	if (!Hurt.empty()) { Hurt = " " + Hurt + (Hurt.find(" and ") == std::string::npos ? " is hurt." : " are hurt."); }

	if (bHeld)
	{
		++Trouble.Held;
		Trouble.Strength = ToHundred(Trouble.Strength - 12 - Trouble.Defense / 10);
		Trouble.Works[Post] = std::max(0, Trouble.Works[Post] - 35);
		Rile(3);
		Announce("The troops come at " + Name + ", and the town holds. The trucks back away under a rain of potatoes." + Hurt);
	}
	else
	{
		Trouble.Taken |= 1 << Post;
		Trouble.Works[Post] = 0;
		Trouble.Strength = ToHundred(Trouble.Strength - 3);
		Announce("The troops take " + Name + ". There's wire across the road and a checkpoint by nightfall." + Hurt);
	}
	for (Player& Human : Humans)
	{
		if (Human.Part.LastStood != Trouble.NextPush) { continue; }
		++Human.Part.Stood;
		if (!bHeld) { Human.Part.Marked = std::max(Human.Part.Marked, Clock + 36); Tell(Human.Id, "Somebody had a camera. The troops know your face, and they'll be looking for you for a day and a half."); }
		for (Npc& Person : People) { if (HasPart(Person) && HasMet(Human.Id, Person.Id) && StandOf(Person.Id) >= FirmStand) { Shift(Person, Human.Id, 4.f, 0.f, 6.f); } }
	}
	Trouble.Defense = 0;
	if (Trouble.Strength == 0) { SetUnrest(UnrestStage::Won); return; }
	if (Trouble.Taken == (1 << PostCount) - 1) { SetUnrest(UnrestStage::Lost); return; }
	// Somewhere else next time, if there is anywhere else.
	Trouble.PushAt = static_cast<int>(Roll() * PostCount) % PostCount;
	for (int Try = 0; Try < 2 * PostCount && ((Trouble.Taken & (1 << Trouble.PushAt)) || (Try < PostCount && Trouble.PushAt == Post)); ++Try) { Trouble.PushAt = (Trouble.PushAt + 1) % PostCount; }
	Trouble.NextPush = (Clock / 24 + (Roll() < 0.6f ? 2 : 3)) * 24 + 8 + static_cast<int>(Roll() * 12.f);
}

void Sim::UpdateUnrest()
{
	const int HourOfDay = Clock % 24, Days = (Clock - Trouble.Since) / 24;
	for (auto Next = Detained.begin(); Next != Detained.end();)
	{
		if (Clock < Next->second) { ++Next; continue; }
		Npc* Person = FindNpc(Next->first);
		if (Person && Person->Alive && Person->Where == Place::Jail)
		{
			Person->Where = Place::City;
			for (const Player& Human : Humans) { if (HasMet(Human.Id, Person->Id)) { Tell(Human.Id, "The troops let " + Person->Name + " go."); } }
		}
		Next = Detained.erase(Next);
	}
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	if (Now == UnrestStage::Occupied)
	{
		if (Trouble.Strength == 0) { SetUnrest(UnrestStage::Won); return; }
		if (Clock == Trouble.NextPush - 12) { Announce("Word gets around: the troops are lining up trucks for " + std::string(NameOfPost(Trouble.PushAt)) + ". They'll come around " + OnClock(Trouble.NextPush) + ". Whoever wants to be there should be there early."); }
		if (Clock >= Trouble.NextPush) { Push(); return; }
		if (Clock % 6 == 0) { for (int Post = 0; Post < PostCount; ++Post) { if (Trouble.Taken & (1 << Post)) { Supply[Sim::PostWork(Post)] = std::max(5, SupplyOf(Sim::PostWork(Post)) - 4); } } } // nothing gets through
	}
	if (HourOfDay != 7) { return; }

	const std::vector<const char*>& Paper = NewsOf(Now);
	if (Days > 0 && Days % 2 == 0 && Trouble.Told < static_cast<int>(Paper.size())) { Announce(Paper[static_cast<size_t>(Trouble.Told++)]); }
	switch (Now)
	{
	case UnrestStage::Quiet: if (Clock / 24 >= UnrestDay) { SetUnrest(UnrestStage::Grumbling); } return;
	case UnrestStage::Grumbling: case UnrestStage::Protests: case UnrestStage::RevoltTalk:
		Rile(DailyAnger);
		if (Now == UnrestStage::RevoltTalk) { for (int& Works : Trouble.Works) { Works = std::max(Works, std::min(Trouble.Anger / 4, 4 * Days)); } } // the first sandbags, with or without you
		if (Now == UnrestStage::RevoltTalk && Days >= StageDays && Trouble.Anger <= CalmAnger) { SetUnrest(UnrestStage::Truce); return; } // somebody has talked a lot of people down
		if (Days >= StageDays && Trouble.Anger >= AngerFor[Trouble.Stage]) { SetUnrest(static_cast<UnrestStage>(Trouble.Stage + 1)); }
		return;
	case UnrestStage::Occupied:
	{
		if (Days >= WornOutDays) { SetUnrest(UnrestStage::Truce); return; }
		for (Npc& Person : People) { if (HasPart(Person) && (HasQuirk(Person, Quirk::Worrier) || HasQuirk(Person, Quirk::Timid))) { float& Safety = Person.Needs[static_cast<int>(Need::Safety)]; Safety = std::max(0.65f, Safety); } }
		if (Days < 1 || Detained.size() >= 3 || Roll() > 0.3f) { return; }
		std::vector<PersonId> Loud;
		for (const Npc& Person : People) { if (HasPart(Person) && !IsOut(Person.Id) && StandOf(Person.Id) >= 40) { Loud.push_back(Person.Id); } }
		if (Loud.empty()) { return; }
		const PersonId Taken = Loud[std::min(Loud.size() - 1, static_cast<size_t>(Roll() * static_cast<float>(Loud.size())))];
		Detain(Taken, 72);
		Rile(2);
		Announce("Soldiers took " + NameOf(Taken) + " out of bed before dawn. They say it's for three days, and that it's for questions.");
		return;
	}
	case UnrestStage::Lost:
		if (Days == MartialDays) { TroopsLeave(); Trouble.Taken = 0; Announce("The last of the trucks leaves town, and the curfew ends. Nobody waves."); }
		if (Days >= CalmDays) { SetUnrest(UnrestStage::Grumbling); }
		return;
	default: return;
	}
}

// Out after curfew. In bed, in a house, at work or in the hospital nobody bothers you.
void Sim::UpdateCurfew(Player& Who)
{
	if (!IsCurfew() || !Who.Ready || Who.Inside != -1 || Who.Sheltered || Who.Asleep > 0 || Who.OnShift || Clock < Who.InHospital || InCustody(Who.Id) || Who.Part.Side == static_cast<int>(Side::Troops)) { return; }
	if (Roll() > 0.2f * SightFactor(Who.Id)) { return; }
	if (Clock < Who.Part.Marked || (Who.Part.Side == static_cast<int>(Side::Town) && Roll() < 0.3f))
	{
		Who.Part.Marked = std::max(Who.Part.Marked, Clock + 1);
		Tell(Who.Id, "A spotlight catches you after curfew, and somebody has your picture on a list.");
		Arrest(Who.Id);
		return;
	}
	bool bGoods = false;
	for (int Index = 0; Index < static_cast<int>(Drug::Count); ++Index) { bGoods = bGoods || Who.Goods[Index] > 0 || Who.Bagged[Index] > 0; Who.Goods[Index] = Who.Bagged[Index] = 0; }
	const bool bPaid = Pay(Who, 60);
	Strain(Who, 8);
	Tell(Who.Id, std::string("A patrol stops you after curfew. ") + (bPaid ? "The fine is $60." : "You can't pay the fine, so they keep you standing against a truck for an hour.") + (bGoods ? " They empty your pockets into a bag, and what you were carrying is gone." : ""));
}

// What you can do about it

void Sim::UnrestChoices(const Player& Who, const Nearby& Here, std::vector<Choice>& Out) const
{
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	if (Now < UnrestStage::Protests || Now > UnrestStage::Occupied || Who.Inside != -1) { return; }
	const auto Offer = [&Out](Act What, const std::string& Label) { Choice Next; Next.What = What; Next.Label = Label; Out.push_back(Next); };
	const Side Of = static_cast<Side>(Who.Part.Side);
	const Cause& Part = Who.Part;
	const bool bTroops = Now == UnrestStage::Occupied, bFree = Part.LastAct < Clock;
	const int Post = PostAt(Here), HourOfDay = Clock % 24;
	const bool bTaken = Post >= 0 && (Trouble.Taken & (1 << Post));
	const Npc* Person = FindNpc(Here.Who);

	if (Post == 1 && Of != Side::Troops && HourOfDay >= 9 && HourOfDay < 21 && Clock - Part.LastMarch >= 20) { Offer(Act::March, bTroops ? "Join the march, soldiers or not" : "Join the march"); }
	const bool bBoxes = Now > UnrestStage::Protests || Trouble.Told > 0; // once the paper has said they're there
	if (Here.Work == LibraryWork && bFree && bBoxes && Trouble.Leaked == 0 && Part.Files < AllFiles && Clock - Part.LastFile >= 20 && HourOfDay >= 9 && HourOfDay < 18) { Offer(Act::DigRecords, "Go through the government boxes (" + std::to_string(Part.Files) + " of 3 found)"); }
	if (Part.Files >= AllFiles && Trouble.Leaked == 0)
	{
		if (Here.Work == LibraryWork || (Post == 0 && !bTaken)) { Offer(Act::PublishFiles, "Print the files and hand them out"); }
		if (Post == 1) { Offer(Act::BuryFiles, "Sell the files to the man from Washington (" + PaidOut(HushMoney) + ")"); }
	}
	if (Now >= UnrestStage::RevoltTalk && Clock - Part.LastSide >= 24)
	{
		if (Of != Side::Town && Post >= 0 && !bTaken) { Offer(Act::JoinTown, Of == Side::Troops ? "Change sides and join the committee" : "Join the town committee"); }
		if (Of != Side::Troops && (Here.Work == PoliceHouse || bTaken) && Clock >= Part.Marked) { Offer(Act::JoinTroops, Of == Side::Town ? "Change sides and work for the troops" : bTroops ? "Offer to help the troops" : "Sign up as a federal deputy"); }
	}
	if (Of != Side::None && Clock - Part.LastSide >= 24) { Offer(Act::LeaveSide, Of == Side::Town ? "Leave the committee" : "Quit working for the government"); }
	if (Person && HasPart(*Person) && !IsSleeping(Person->Id) && !IsOut(Person->Id) && Of != Side::None)
	{
		const int Stand = StandOf(Person->Id);
		if (bFree && WillDeal(Person->Id, Who.Id) && (Of == Side::Town ? Stand < 60 : Stand > -60)) { Offer(Act::WinOver, Of == Side::Town ? "Talk them into standing with the town" : "Talk them out of the uprising"); }
		if (Of == Side::Troops && bTroops && bFree && Stand >= FirmStand && Person->CrewOf != Who.Id) { Offer(Act::Inform, "Give their name to the troops ($150)"); }
	}
	if (Post >= 0 && !bTaken && Of == Side::Town && Now >= UnrestStage::RevoltTalk)
	{
		if (bFree && Trouble.Works[Post] < 100 && (Who.Boards >= BoardsEach || Who.Logs > 0)) { Offer(Act::Barricade, std::string("Build up the barricade (") + std::to_string(Trouble.Works[Post]) + "%, uses " + (Who.Boards >= BoardsEach ? "4 boards)" : "a log)")); }
		if (bTroops && Trouble.PushAt == Post && Clock >= Trouble.NextPush - GatherHours && Part.LastStood != Trouble.NextPush) { Offer(Act::HoldLine, "Hold the line"); }
	}
	if (!bTroops) { return; }
	if (Of == Side::Town && (bTaken || Here.Work == PoliceHouse) && Clock - Part.LastAct >= 12) { Offer(Act::Sabotage, "Cut the power to their lights and radios"); }
	if (Of == Side::Troops && Post >= 0 && bFree) { Offer(Act::ManCheckpoint, "Check papers at the checkpoint"); }
	const Npc* Captain = nullptr;
	for (const Npc& Other : People) { if (Other.Name == CaptainName && IsAround(Other)) { Captain = &Other; } }
	const bool bHeard = SkillLevel(Who.Id, Skill::Charisma) >= 3 || Trouble.Leaked == 1 || (Captain && Who.Secrets.count(Captain->Id));
	if (Captain && (Here.Who == Captain->Id || Post == 1) && bHeard && (Trouble.Held > 1 || Trouble.Strength < 60 || Trouble.Leaked == 1) && Clock >= Part.Marked && Clock - Part.LastTruce >= 24) { Offer(Act::Broker, "Get both sides to sit down and talk"); }
}

// Everybody you know hears which side you're on, and so does everybody they know.
void Sim::TakeSide(Player& Who, Side With)
{
	const Side Before = static_cast<Side>(Who.Part.Side);
	Who.Part.Side = static_cast<int>(With);
	Who.Part.LastSide = Clock;
	const float Turn = static_cast<float>((With == Side::Town ? 1 : With == Side::Troops ? -1 : 0) - (Before == Side::Town ? 1 : Before == Side::Troops ? -1 : 0));
	for (Npc& Person : People)
	{
		if (!IsAround(Person) || !HasMet(Who.Id, Person.Id)) { continue; }
		const int Stand = StandOf(Person.Id);
		if (Stand >= FirmStand) { Shift(Person, Who.Id, 6.f * Turn, 0.f, 4.f * Turn); }
		if (Stand <= -FirmStand) { Shift(Person, Who.Id, -6.f * Turn, 0.f, -4.f * Turn); }
	}
}

void Sim::SeenHelping(Player& Who, const Nearby& Here, bool bTown)
{
	for (PersonId Id : Here.Witnesses)
	{
		Npc* Person = FindNpc(Id);
		if (!Person || !IsAround(*Person)) { continue; }
		const int Stand = StandOf(Id) * (bTown ? 1 : -1);
		if (Person->Job == Role::Soldier && bTown) { Who.Part.Marked = std::max(Who.Part.Marked, Clock + 24); }
		else if (Stand >= FirmStand) { Shift(*Person, Who.Id, 2.5f, 0.f, 3.f); }
		else if (Stand <= -FirmStand) { Shift(*Person, Who.Id, -4.f, 0.f, -3.f); }
	}
}

std::string Sim::DoUnrest(Player& Who, const Nearby& Here, Act What)
{
	const bool bTroops = Trouble.Stage == static_cast<int>(UnrestStage::Occupied);
	const int Post = PostAt(Here);
	switch (What)
	{
	case Act::March:
	{
		Who.Part.LastMarch = Clock;
		Who.Lonely = std::max(0, Who.Lonely - 25);
		Who.Bored = std::max(0, Who.Bored - 25);
		Practise(Who.Id, Skill::Charisma, 12);
		Felt(Who, Moment::Marched);
		Rile(3);
		SeenHelping(Who, Here, true);
		if (bTroops && Roll() < 0.35f) { Who.Part.Marked = Clock + 24; return "You get as far as the courthouse steps before the gas comes. Somebody writes your name down."; }
		static const char* const Loud[] = {"You carry one end of a banner around the block and shout until you're hoarse.", "Somebody hands you a sign, somebody else hands you a coffee, and you know half the names by the end.", "Two old men who haven't talked in years are holding up the same sign. You march behind them.",
			"A neighbor yells that you're helping the enemy. You keep walking, and so does everybody else."};
		static const char* const Silent[] = {"You walk past the soldiers with everybody else. Nobody says a word, and that's worse than shouting.", "You link arms with whoever is next to you. The soldiers look about nineteen.", "The line of soldiers doesn't move. Neither do you, for an hour."};
		return bTroops ? Silent[Clock / 24 % 3] : Loud[Clock / 24 % 4];
	}
	case Act::JoinTown: TakeSide(Who, Side::Town); return bTroops ? "You're in. Bring boards, bring logs, and be at the barricade when they come." : "You sign the list. It's a longer list than you thought. They need boards, they need numbers, and they need to know what's in those boxes at the library.";
	case Act::JoinTroops: TakeSide(Who, Side::Troops); return bTroops ? "They give you an armband and a clipboard. The armband itches." : "You raise your right hand and get a badge that says Special Deputy. Keep the peace, they tell you. Talk people down before somebody gets hurt.";
	case Act::LeaveSide: TakeSide(Who, Side::None); return "You're out of it, as far as anybody ever is.";
	case Act::DigRecords: Who.Part.LastAct = Clock; BeginGame(Who, Task::DigRecords, Here); return std::string();
	case Act::PublishFiles:
		Trouble.Leaked = 1;
		Who.Part.Files = 0;
		Rile(20);
		if (bTroops) { Trouble.Strength = ToHundred(Trouble.Strength - 12); }
		Practise(Who.Id, Skill::Charisma, 30);
		for (Npc& Person : People) { if (HasPart(Person) && HasMet(Who.Id, Person.Id)) { Shift(Person, Who.Id, 4.f, 0.f, 8.f); } }
		Announce("Copies of the government's own files are on every windshield in town. Secretary Vail and Senator Strand made money on every shell, and held back the list of the dead until after the vote.");
		return bTroops ? "By noon even the soldiers are reading it." : "The copier runs until it smells of smoke. By noon everybody has read it.";
	case Act::BuryFiles:
	{
		Trouble.Leaked = 2;
		Who.Part.Files = 0;
		Earn(Who, HushMoney, false);
		Rile(-15);
		Strain(Who, 10);
		if (Roll() > 0.4f) { return "He counts out " + PaidOut(HushMoney) + " and burns the pages in a wastebasket. \"What files?\" he says."; }
		for (Npc& Person : People) { if (HasPart(Person) && HasMet(Who.Id, Person.Id) && StandOf(Person.Id) > -FirmStand) { Shift(Person, Who.Id, -15.f, 0.f, -15.f); } }
		return "He counts out " + PaidOut(HushMoney) + " and burns the pages. The janitor saw it through the glass, and by evening so has everybody else.";
	}
	case Act::WinOver: Who.Part.LastAct = Clock; BeginGame(Who, Task::WinOver, Here); return std::string();
	case Act::Barricade:
		Who.Part.LastAct = Clock;
		if (Who.Boards >= BoardsEach) { Who.Boards -= BoardsEach; } else { --Who.Logs; }
		BeginGame(Who, Task::FillSandbags, Here, UnrestSubject + Post);
		return std::string();
	case Act::HoldLine: Who.Part.LastStood = Trouble.NextPush; BeginGame(Who, Task::HoldLine, Here, UnrestSubject + Post); return std::string();
	case Act::Sabotage: Who.Part.LastAct = Clock; BeginGame(Who, Task::CutPower, Here, UnrestSubject + std::max(0, Post)); return std::string();
	case Act::ManCheckpoint: Who.Part.LastAct = Clock; BeginGame(Who, Task::CheckPapers, Here, UnrestSubject + Post); return std::string();
	case Act::Broker: Who.Part.LastTruce = Clock; BeginGame(Who, Task::Broker, Here); return std::string();
	case Act::Inform:
	{
		Who.Part.LastAct = Clock;
		const std::string Name = NameOf(Here.Who);
		const bool bFound = Roll() < 0.5f || Here.Witnesses.size() > 1;
		Earn(Who, 150, false);
		Rile(2);
		Detain(Here.Who, 72);
		if (!bFound) { return "You say a name into a radio. A truck comes for " + Name + " an hour later, and nobody looks at you."; }
		Shift(*FindNpc(Here.Who), Who.Id, -60.f, 5.f, -30.f);
		for (const auto& Tie : FindNpc(Here.Who)->Ties) { if (Npc* Close = FindNpc(Tie.first)) { Shift(*Close, Who.Id, -30.f, 0.f, -20.f); } }
		return Name + " looks straight at you while they load the truck. Their family will hear about it.";
	}
	default: return std::string();
	}
}

std::string Sim::UnrestDone(Player& Who, const MiniGame& Done, const Nearby& Here, bool bWon, float Quality)
{
	if (Trouble.Stage < static_cast<int>(UnrestStage::Protests) || Trouble.Stage > static_cast<int>(UnrestStage::Occupied)) { return "It's over. None of that matters now."; }
	const int Post = std::max(0, std::min(PostCount - 1, Done.Subject - UnrestSubject));
	const bool bTown = Who.Part.Side != static_cast<int>(Side::Troops);
	switch (Done.What)
	{
	case Task::DigRecords:
		Practise(Who.Id, Skill::Work, 8);
		if (Quality < 0.6f || Who.Part.Files >= AllFiles) { return "Three hours of dust and nothing you could prove. There are more boxes."; }
		++Who.Part.Files;
		Who.Part.LastFile = Clock;
		return std::string(FileTexts[Who.Part.Files - 1]) + (Who.Part.Files == AllFiles ? " That's all of it. Now decide who gets to see it." : "");
	case Task::WinOver:
	{
		Npc& Person = *FindNpc(Done.Who);
		Practise(Who.Id, Skill::Charisma, 10);
		HadTalk(Who.Id, Done.Who);
		if (Quality < 0.5f) { Shift(Person, Who.Id, -2.f, 0.f, -1.f); return Person.Name + " has heard enough. \"You're not listening to me.\""; }
		int& Moved = Sway[Done.Who];
		const int Before = StandOf(Done.Who);
		Moved = std::max(-60, std::min(60, Moved + static_cast<int>((HasQuirk(Person, Quirk::Stubborn) ? 20.f : HasQuirk(Person, Quirk::Gullible) ? 45.f : 32.f) * Quality) * (bTown ? 1 : -1)));
		Shift(Person, Who.Id, 2.f, 0.f, 3.f);
		Rile(bTown ? 1 : -2);
		const int After = StandOf(Done.Who) * (bTown ? 1 : -1);
		if (After >= FirmStand && Before * (bTown ? 1 : -1) < FirmStand) { return Person.Name + (bTown ? " nods, slowly. \"All right. Tell me where to be.\"" : " lets out a breath. \"All right. I'll stay home. I hope you know what you're doing.\""); }
		return Person.Name + (After >= FirmStand ? (bTown ? " was already with you, and is more so now." : " wants no part of it, and will say so.") : " isn't there yet, but they're thinking about it.");
	}
	case Task::FillSandbags:
		Trouble.Works[Post] = ToHundred(Trouble.Works[Post] + 5 + static_cast<int>(12.f * Quality));
		Practise(Who.Id, Skill::Work, 8);
		Tire(Who, 6, 10);
		SeenHelping(Who, Here, true);
		return "The barricade at " + std::string(NameOfPost(Post)) + " is at " + std::to_string(Trouble.Works[Post]) + "%.";
	case Task::HoldLine:
	{
		Trouble.Defense = std::min(100, Trouble.Defense + 5 + static_cast<int>(30.f * Quality));
		Practise(Who.Id, Skill::Fighting, 15);
		Practise(Who.Id, Skill::Endurance, 10);
		Tire(Who, 12, 20);
		SeenHelping(Who, Here, true);
		std::string Text = Quality >= 0.75f ? "You keep your head down and your corner of the street stays yours." : Quality >= 0.4f ? "You hold on, mostly by not running." : "You spend most of it behind a mailbox.";
		if (Roll() < 0.55f - 0.45f * Quality)
		{
			Hit Blow;
			Blow.Where = PartByChance(Roll());
			Blow.Kind = Roll() < 0.4f ? HitKind::Bullet : HitKind::Blunt;
			Blow.Force = (Blow.Kind == HitKind::Bullet ? 55.f : 30.f) + 40.f * Roll();
			Blow.Dirt = 30;
			Text += Blow.Kind == HitKind::Bullet ? " Then something hits you, hot and hard." : " Then a rifle butt finds you.";
			Injure(Who.Id, Blow);
			PickUp(Who);
		}
		return Text + " Now it's up to everybody else.";
	}
	case Task::CheckPapers:
	{
		const int Paid = 15 + static_cast<int>(30.f * Quality);
		Earn(Who, Paid, false);
		Practise(Who.Id, Skill::Streetwise, 6);
		if (Quality >= 0.5f) { Trouble.Strength = ToHundred(Trouble.Strength + 1); }
		SeenHelping(Who, Here, false);
		return "You get " + PaidOut(Paid) + " for the hour. People you know hand you their papers and look at the ground.";
	}
	case Task::CutPower:
		if (PostAt(Here) != Post && Here.Work != PoliceHouse) { Who.Game.Won = false; return "You lost your chance."; }
		if (!bWon)
		{
			Who.Part.Marked = Clock + 48;
			Scare(Who, Dread::Lockup);
			return "Sparks, and then a flashlight in your face. You run. They got a good look at you.";
		}
		Trouble.Strength = ToHundred(Trouble.Strength - 8);
		Practise(Who.Id, Skill::Sneaking, 20);
		if (PostAt(Here) == Post && (Trouble.Taken & (1 << Post)) && Roll() < 0.6f)
		{
			Trouble.Taken &= ~(1 << Post);
			Trouble.Works[Post] = 10;
			Announce("The lights go out at the checkpoint, and by the time they're back on, " + std::string(NameOfPost(Post)) + " belongs to the town again.");
			return "In the dark you hear them pulling out.";
		}
		return "The lights die, then the radios. It'll take them a day to sort out.";
	case Task::Broker:
		Practise(Who.Id, Skill::Charisma, 25);
		if (Quality < 0.75f) { return "Chairs scrape, and both sides walk out. Tomorrow you can try again."; }
		for (Npc& Person : People) { if (IsAround(Person) && HasMet(Who.Id, Person.Id)) { Shift(Person, Who.Id, 6.f, 0.f, 15.f); } }
		SetUnrest(UnrestStage::Truce);
		return "It takes until four in the morning. Captain Stroud signs first.";
	default: return std::string();
	}
}

// What everybody in town knows and thinks about it

std::vector<std::string> Sim::PoliticsOf(PersonId NpcId) const
{
	const Npc* Person = FindNpc(NpcId);
	if (!Person) { return {"I'd rather not say."}; }
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	const int Stand = StandOf(NpcId);
	if (Person->Job == Role::Soldier)
	{
		return {"I go where they send me. I didn't pick this town.", "You think I like this? I've got a street just like this one at home.", "Curfew's at ten. Please don't make it my problem.", "Talk to the captain. I just stand here."};
	}
	if (Now == UnrestStage::Quiet) { return {"Washington's a long way from here. Mostly I like it that way.", "They all promise the same thing. Then the roads stay broken.", "I vote, I pay my taxes, and I try not to watch the news."}; }
	if (Now == UnrestStage::Won) { return Stand <= -FirmStand ? std::vector<std::string>{"So we won. Now who's going to pay for the roads? Nobody thought about that.", "I still say we got lucky."} : std::vector<std::string>{"We told Washington no, and it stuck. I still can't believe it.", "My whole paycheck, and it's mine. I framed the first one.", "Next time they want a war, they can ask us first."}; }
	if (Now == UnrestStage::Truce) { return {"Nobody got everything they wanted. I'm told that's how you know it's fair.", "Three percent. I can live with three percent. I couldn't live with soldiers on my lawn.", "It's quiet. I'll take quiet."}; }
	if (Now == UnrestStage::Lost) { return Stand <= -FirmStand ? std::vector<std::string>{"I said this would happen. Nobody listened.", "Maybe now things can go back to normal."} : std::vector<std::string>{"They took the streets. They didn't change anybody's mind.", "Not here. Not out loud.", "I look at the ground a lot these days."}; }
	const bool bOccupied = Now == UnrestStage::Occupied, bTalk = Now == UnrestStage::RevoltTalk;
	std::vector<std::string> Out;
	if (Stand >= FirmStand)
	{
		if (bOccupied) { Out = {"They put soldiers on our street. Ours. Over a tax.", "I never thought I'd be filling sandbags at my age. Here I am.", "I've got no quarrel with those kids in uniform. I've got one with whoever sent them.", "If they come down my street, I'll be standing in it."}; }
		else if (bTalk) { Out = {"I never thought I'd say the word revolution with a straight face.", "We've written letters. We've marched. What's left?", "If Washington won't listen, let it run without our money for a while.", "The committee needs boards, and people who show up."}; }
		else { Out = {"Another war for Israel, and my road's still full of holes. Nobody asked me.", "They send our money overseas by the billion and tell us there's none for the hospital.", "Four wars in ten years. Every one was going to be the short one.", "I don't care whose war it is. I want our people home."}; }
	}
	else if (Stand <= -FirmStand)
	{
		if (bOccupied) { Out = {"I don't like the soldiers. I like barricades even less.", "They'd have left us alone if we'd paid what everybody else pays.", "Somebody's going to get killed over a tax, and then what?"}; }
		else if (bTalk) { Out = {"Revolution? Half of them can't run a bake sale.", "You don't burn the house down because the roof leaks.", "I love this country. I'm not going to pretend I don't because of one bad year."}; }
		else { Out = {"Israel's an ally. You don't walk out on an ally because it got expensive.", "The world's dangerous. I'd rather we fought over there than here.", "It's easy to hold up a sign. Somebody has to make the hard decisions."}; }
	}
	else
	{
		if (bOccupied) { Out = {"I keep the curtains shut and hope it's somebody else's street.", "Both sides came to my door today. I gave them both coffee.", "I just want to get to work without showing my papers."}; }
		else if (bTalk) { Out = {"Ask me on Monday and I'm with them. By Friday I'm scared again.", "They're right about the war. I'm not sure they're right about the rest.", "I've got neighbors on both sides of this, and I like most of them."}; }
		else { Out = {"I don't know what the right thing is over there. I know what my paycheck looks like.", "My sister says one thing, my boss says the other. I nod.", "War tax. They could at least have given it a nicer name."}; }
	}
	if (Trouble.Leaked == 1) { Out.push_back(Stand <= -FirmStand ? "I defended those people. Then I read what Vail and Strand did. I haven't said much since." : "Vail and Strand got paid for every shell. They sat on the list of our dead until the votes were in. I read it twice."); }
	if (Trouble.Leaked == 2 && !bOccupied) { Out.push_back("There was something in those boxes at the library. Now there isn't. Funny."); }
	return Out;
}

std::string Sim::UnrestFacts(PersonId NpcId) const
{
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	if (Now == UnrestStage::Quiet) { return std::string(); }
	static const char* const Told[] = {"", "The country is at war again, alongside Israel, and a war tax comes out of every paycheck. People in town are starting to grumble.", "There are marches at the courthouse against the war, the aid money and the war tax.",
		"A town committee is talking about revolution and has stopped paying the war tax.", "Federal troops are in town, with a curfew from ten at night until five. The town has barricades.", "The town stood up to federal troops and they left. The war tax is gone.",
		"The troops left after a truce. The town pays a smaller war tax until there's a vote.", "Federal troops crushed the town's uprising. People are careful about what they say."};
	const int Stand = StandOf(NpcId);
	std::string Out = std::string("In the news: ") + Told[Trouble.Stage];
	if (Trouble.Leaked == 1) { Out += " Leaked files show that two officials, Defense Secretary Conrad Vail and Senator Dana Strand, got rich off the war."; }
	const Npc* Person = FindNpc(NpcId);
	Out += Person && Person->Job == Role::Soldier ? " You are one of the soldiers, under orders and far from home." : Stand >= FirmStand ? " You side with the people who are angry at the government." : Stand <= -FirmStand ? " You think the government is mostly right, or at least that an uprising is a mistake." : " You're torn about it.";
	return Out + " The quarrel is with what the government decides. Never blame a people or a religion for it, and if somebody else does, tell them they're wrong.\n";
}

std::string Sim::UnrestText(PersonId PlayerId) const
{
	const Player* Human = FindPlayer(PlayerId);
	const UnrestStage Now = static_cast<UnrestStage>(Trouble.Stage);
	if (!Human || Now == UnrestStage::Quiet) { return std::string(); }
	static const char* const Lines[] = {"", "The war and the war tax have people grumbling", "People are marching at the courthouse", "The town committee is talking about revolution", "Federal troops are in town", "The town won. The troops are gone", "A truce. The troops are gone", "The troops put the uprising down"};
	std::string Out = Lines[Trouble.Stage];
	if (WarTax() > 0) { Out += ". War tax: " + std::to_string(WarTax()) + "% of your pay"; }
	if (Now < UnrestStage::Occupied) { Out += "\nThe town's anger: " + std::to_string(Trouble.Anger) + " out of 100"; }
	if (Now > UnrestStage::Occupied) { return Out; }
	const Cause& Part = Human->Part;
	if (Part.Side) { Out += Part.Side == static_cast<int>(Side::Town) ? "\nYou're on the town committee" : "\nYou work for the government"; }
	else if (Now == UnrestStage::RevoltTalk) { Out += "\nThe committee signs people up on 5th Avenue and at the courthouse. The police station is swearing in deputies"; }
	if (Now >= UnrestStage::Protests && Trouble.Leaked == 0) { Out += "\nGovernment files found at the library: " + std::to_string(Part.Files) + " of 3"; }
	if (Now != UnrestStage::Occupied) { return Out; }
	Out += std::string("\nThe troops are ") + (Trouble.Strength >= 60 ? "strong" : Trouble.Strength >= 35 ? "tired" : Trouble.Strength >= 15 ? "wavering" : "about to leave") + ". Curfew from 10 PM to 5 AM";
	for (int Post = 0; Post < PostCount; ++Post) { Out += "\n" + Uppered(NameOfPost(Post)) + ": " + (Trouble.Taken & (1 << Post) ? "held by the troops" : "barricade at " + std::to_string(Trouble.Works[Post]) + "%"); }
	if (Clock >= Trouble.NextPush - 12) { Out += "\nThe troops will come for " + std::string(NameOfPost(Trouble.PushAt)) + " around " + OnClock(Trouble.NextPush); }
	if (Clock < Part.Marked) { Out += "\nThe troops are looking for you, for another " + std::to_string(Part.Marked - Clock) + " hours"; }
	return Out;
}
}
