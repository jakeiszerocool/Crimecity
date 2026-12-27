#include "StarterTown.h"
#include "TownPool.h"

namespace Town
{
namespace
{
PersonId Add(Sim& World, const char* Name, Role Job, Place Where, Traits Personality, const char* Likes, const char* Dislikes, const char* Goal)
{
	Npc Person;
	Person.Name = Name;
	Person.Job = Job;
	Person.NextJob = Job;
	Person.Where = Where;
	Person.Personality = Personality;
	Person.Likes = Likes;
	Person.Dislikes = Dislikes;
	Person.Goal = Goal;
	return World.AddNpc(Person);
}

void Past(Sim& World, PersonId Id, const char* Backstory, const char* Secret, int Worth, const char* Voice)
{
	Npc* Person = World.FindNpc(Id);
	Person->Backstory = Backstory;
	Person->Secret = Secret;
	Person->SecretWorth = Worth;
	Person->Voice = Voice;
}

void Dream(Sim& World, PersonId Id, const char* News, const char* NextGoal)
{
	Npc* Person = World.FindNpc(Id);
	Person->GoalNews = News;
	Person->NextGoal = NextGoal;
}

void Favor(Sim& World, PersonId Giver, GigKind Kind, PersonId Target, int Pay, const char* Text)
{
	Gig Wanted;
	Wanted.Kind = Kind;
	Wanted.Giver = Giver;
	Wanted.Target = Target;
	Wanted.Pay = Pay;
	Wanted.Text = Text;
	World.FindNpc(Giver)->Work.push_back(Wanted);
}
}

// What the pool would have rolled for them, chosen by hand.
void Nature(Sim& World, PersonId Id, std::initializer_list<Quirk> Quirks, std::initializer_list<const char*> Loves, const Physique& Looks)
{
	Npc* Person = World.FindNpc(Id);
	for (const Quirk Next : Quirks) { Person->Quirks.push_back(static_cast<int>(Next)); }
	for (const char* Name : Loves) { Person->Interests.push_back(InterestCalled(Name)); }
	Person->Looks = Looks;
}

void BuildStarterTown(Sim& World)
{
	// Traits: bravery, temper, loyalty, honesty
	const PersonId Marcus = Add(World, "Marcus Bell", Role::Clerk, Place::City, {0.35f, 0.4f, 0.7f, 0.8f}, "old soul records", "being rushed", "buy the store from the owner");
	const PersonId Dee = Add(World, "Dee Bell", Role::Civilian, Place::City, {0.8f, 0.75f, 0.95f, 0.6f}, "boxing", "bullies", "open a gym");
	const PersonId Ruiz = Add(World, "Officer Ruiz", Role::Cop, Place::City, {0.8f, 0.4f, 0.6f, 0.9f}, "black coffee", "loose ends", "make detective");
	const PersonId Hanley = Add(World, "Officer Hanley", Role::Cop, Place::City, {0.6f, 0.7f, 0.3f, 0.2f}, "easy money", "paperwork", "retire early");
	const PersonId Priya = Add(World, "Priya Nair", Role::Civilian, Place::City, {0.5f, 0.2f, 0.6f, 0.9f}, "crosswords", "shouting", "finish nursing school");
	const PersonId Tomas = Add(World, "Tomas Vega", Role::Civilian, Place::City, {0.2f, 0.3f, 0.5f, 0.5f}, "pigeons", "guns", "pay off a debt");
	const PersonId Joy = Add(World, "Joy Okafor", Role::Civilian, Place::Motel, {0.6f, 0.5f, 0.6f, 0.4f}, "gossip", "cheap tippers", "take over the motel bar");
	const PersonId Sal = Add(World, "Sal Greco", Role::Gangster, Place::Motel, {0.75f, 0.6f, 0.7f, 0.2f}, "good shoes", "loud people", "run the whole block");
	const PersonId Nix = Add(World, "Nix", Role::Gangster, Place::City, {0.7f, 0.9f, 0.4f, 0.3f}, "fast cars", "being laughed at", "get out from under Sal");
	const PersonId Walt = Add(World, "Walt Emmerich", Role::Civilian, Place::Motel, {0.4f, 0.3f, 0.4f, 0.7f}, "fishing", "change", "see the ocean once more");

	struct Figure { PersonId Who; int Age; bool Woman; };
	for (const Figure& Own : {Figure{Marcus, 34, false}, Figure{Dee, 29, true}, Figure{Ruiz, 36, true}, Figure{Hanley, 51, false}, Figure{Priya, 26, true},
		Figure{Tomas, 31, false}, Figure{Joy, 43, true}, Figure{Sal, 62, false}, Figure{Nix, 27, false}, Figure{Walt, 71, false}})
	{
		World.FindNpc(Own.Who)->Age = Own.Age;
		World.FindNpc(Own.Who)->Woman = Own.Woman;
	}

	// Height, muscle, fat, skin, hair, cut, shirt, and something you'd know them by.
	Nature(World, Marcus, {Quirk::Worrier, Quirk::SoftHeart}, {"old records", "yard sales"}, {178, 32, 40, 4, 0, 0, 3, MarkCalled("thick glasses")});
	Nature(World, Dee, {Quirk::Loyal, Quirk::HardWorker, Quirk::Tough}, {"boxing on television", "lifting weights"}, {175, 78, 24, 4, 0, 4, 7, MarkCalled("a boxer's nose")});
	Nature(World, Ruiz, {Quirk::ByTheBook, Quirk::Sharp}, {"true crime shows", "long runs"}, {168, 52, 28, 2, 0, 3, 0, -1});
	Nature(World, Hanley, {Quirk::SelfFirst, Quirk::TakesItEasy}, {"football on Sundays", "ice fishing"}, {183, 40, 72, 0, 5, 3, 0, MarkCalled("a mustache")});
	Nature(World, Priya, {Quirk::HardWorker, Quirk::SoftHeart}, {"crosswords", "knitting"}, {163, 30, 28, 3, 0, 1, 5, -1});
	Nature(World, Tomas, {Quirk::Timid, Quirk::Worrier}, {"bird watching"}, {170, 26, 22, 2, 0, 5, 9, MarkCalled("a feather stuck to one sleeve")});
	Nature(World, Joy, {Quirk::Gossip, Quirk::Outgoing}, {"country music", "yard sales"}, {166, 30, 52, 5, 0, 2, 2, MarkCalled("a silver bracelet")});
	Nature(World, Sal, {Quirk::HoldsGrudges, Quirk::Snob}, {"poker night", "old coins"}, {171, 34, 58, 1, 5, 3, 11, MarkCalled("a very good suit")});
	Nature(World, Nix, {Quirk::Hothead, Quirk::ThrillSeeker, Quirk::StickyFingers}, {"stock car races", "motorcycles"}, {180, 44, 18, 0, 1, 4, 6, MarkCalled("a scar through one eyebrow")});
	Nature(World, Walt, {Quirk::TightLipped, Quirk::Loner}, {"fly fishing", "ice fishing"}, {176, 30, 36, 0, 6, 3, 8, MarkCalled("a full beard")});

	World.SetTie(Dee, Marcus, "sister", "brother");
	World.SetTie(Priya, Marcus, "friend", "friend");
	World.SetTie(Tomas, Joy, "cousin", "cousin");
	World.SetTie(Nix, Sal, "employee", "boss");

	// Past, secret, what the secret is worth to them, and how they talk. A person's own story may name others, but the others are never told.
	Past(World, Marcus, "Marcus took the store job for one summer, eleven years ago. He raised Dee after their parents died and never left.",
		"Marcus has been skimming the register to save up for the store, and blames the missing cash on shoplifters.", 200, "soft and polite, finishes other people's sentences when nervous");
	Past(World, Dee, "Dee won nineteen amateur fights and quit the week before turning pro. She says it was her shoulder.",
		"Dee was paid to lose her last fight. The money covered the rent, and Marcus still thinks she got hurt.", 180, "short, direct sentences, with boxing talk");
	Past(World, Ruiz, "Ruiz grew up three streets over and joined the police after a neighbor's case was dropped without a reason.",
		"Ruiz keeps a private file on Officer Hanley at home, which is against every rule there is.", 250, "calm and exact, asks questions instead of making statements");
	Past(World, Hanley, "Hanley was a good cop for six years. Then came the divorce, the boat, and the second mortgage.",
		"Hanley takes an envelope from Sal every month to be somewhere else at the right time.", 400, "jokey and tired, always hinting at a price");
	Past(World, Priya, "Priya works mornings at a care home and studies at night. She has failed one exam, once, and still brings it up.",
		"Priya stitches up people who can't go to a hospital, using supplies she takes from work.", 180, "gentle and quick, gives health advice nobody asked for");
	Past(World, Tomas, "Tomas borrowed money for his mother's surgery. The surgery worked. The interest didn't stop.",
		"Tomas has been telling Sal's people when the police patrols change, to keep his debt from growing.", 90, "mumbles, apologizes, talks about his pigeons when scared");
	Past(World, Joy, "Joy sang in hotel bars in four states before her car died outside this motel. She says the bar picked her.",
		"Joy writes down everything she overhears at the bar in a green notebook hidden behind the ice machine.", 220, "warm and teasing, calls everyone honey, trades stories for stories");
	Past(World, Sal, "Sal started out shining shoes for the men who used to run this block, and outlasted every one of them.",
		"Sal is nearly broke. The cars and the suits are rented, and nobody who works for him knows.", 500, "quiet and courteous, which is worse than shouting");
	Past(World, Nix, "Nix stole a car at fifteen, and it turned out to be Sal's. Working for him was the only way to pay it back.",
		"Nix has a packed bag, a fake license and half of the getaway money in a bus station locker.", 200, "fast and restless, full of dares, quick to take offense");
	Past(World, Walt, "Walt says he drove trucks for thirty years. He knows every back road in the county and never says why.",
		"Walt drove the getaway car in a bank job decades ago. He never spent his share, because two people got hurt.", 150, "slow and dry, answers questions with fishing stories");

	// Who sells, who uses, and who knows about it. Players find this out by asking people who trust them.
	World.FindNpc(Nix)->Sells = static_cast<int>(Drug::Pills);
	World.FindNpc(Sal)->Sells = static_cast<int>(Drug::Cocaine);
	World.FindNpc(Walt)->Sells = static_cast<int>(Drug::Weed);
	World.FindNpc(Tomas)->Uses = static_cast<int>(Drug::Weed);
	World.FindNpc(Joy)->Uses = static_cast<int>(Drug::Weed);
	World.FindNpc(Hanley)->Uses = static_cast<int>(Drug::Pills);
	World.FindNpc(Joy)->Tips = {Walt, Nix};
	World.FindNpc(Tomas)->Tips = {Walt};
	World.FindNpc(Marcus)->Tips = {Nix};
	World.FindNpc(Priya)->Tips = {Nix};
	World.FindNpc(Nix)->Tips = {Sal};
	World.FindNpc(Hanley)->Tips = {Sal};

	Dream(World, Marcus, "Marcus Bell finally bought the store.", "keep the store open for his sister's sake");
	Dream(World, Dee, "Dee Bell opened her own gym.", "train a real champion");
	Dream(World, Ruiz, "Ruiz made detective.", "clean up the department");
	Dream(World, Hanley, "Officer Hanley turned in the badge and retired early.", "catch up on lost time with a boat");
	World.FindNpc(Hanley)->NextJob = Role::Civilian;
	Dream(World, Priya, "Priya Nair passed her last nursing exam.", "open a clinic that asks no questions");
	Dream(World, Tomas, "Tomas Vega paid off his debt.", "build the finest pigeon loft in the county");
	Dream(World, Joy, "Joy Okafor runs the motel bar now.", "bring live music back to town");
	Dream(World, Sal, "Sal Greco runs the whole block now.", "make sure nobody takes it away");
	Dream(World, Nix, "Nix walked away from Sal and lived.", "win a race that is actually legal");
	World.FindNpc(Nix)->NextJob = Role::Civilian;
	Dream(World, Walt, "Walt Emmerich saw the ocean, and came back.", "teach somebody to fish");

	// Personal jobs, in the order they are offered. Each one also moves that person closer to their goal.
	Favor(World, Marcus, GigKind::Deliver, Dee, 40, "Dee forgot her lunch again. Could you take it to her?");
	Favor(World, Marcus, GigKind::Scare, Nix, 110, "Nix keeps helping himself to the shelves. Tell him to stop, and make him believe it.");
	Favor(World, Dee, GigKind::Scare, Hanley, 160, "Hanley leans on people who can't push back. Somebody should lean on him.");
	Favor(World, Dee, GigKind::Deliver, Priya, 50, "I owe Priya for patching me up. Get this to her for me.");
	Favor(World, Ruiz, GigKind::Deliver, Joy, 70, "Joy hears things. Take her this note, and don't read it.");
	Favor(World, Hanley, GigKind::Deliver, Sal, 90, "Give this to Sal. You didn't get it from me.");
	Favor(World, Priya, GigKind::Deliver, Tomas, 40, "Tomas won't pick up his medicine. Will you take it to him?");
	Favor(World, Priya, GigKind::Deliver, Walt, 40, "Walt needs these pills, and he won't admit it.");
	Favor(World, Tomas, GigKind::Deliver, Sal, 60, "It's this month's payment. I can't look Sal in the eye again. Please?");
	Favor(World, Tomas, GigKind::Scare, Nix, 90, "Nix collects for Sal, and he scares my birds. Could you scare him back?");
	Favor(World, Joy, GigKind::Deliver, Tomas, 50, "My cousin left his jacket at the bar, honey. Take it to him.");
	Favor(World, Sal, GigKind::Scare, Tomas, 130, "Tomas has forgotten who he owes. Remind him. Politely, the first time.");
	Favor(World, Sal, GigKind::Rob, Nobody, 180, "The store on the corner stopped paying for protection. Show them what it was for.");
	Favor(World, Nix, GigKind::Rob, Nobody, 140, "Bet you can't clean out that register. Prove me wrong and I'll pay you on top.");
	Favor(World, Nix, GigKind::Deliver, Walt, 80, "The old man knows a guy who makes papers. Take him my photo. Not a word to Sal.");
	Favor(World, Walt, GigKind::Deliver, Priya, 60, "Take this envelope to the nurse. Say it fell off a truck.");

	// Pre-written lines, for when the online AI is off.
	struct Script { PersonId Who; const char* Normal; const char* Friendly; const char* Refuse; const char* Flee; const char* Fight; const char* Arrest; };
	const Script Scripts[] = {
		{Marcus, "Hi there. Take your time, nobody's rushing you.", "Hey, it's you! I've got a record on you'd like.", "We're, uh, closed. To you, I mean.", "Take whatever you want, just don't hurt anybody.", nullptr, nullptr},
		{Dee, "You here to talk or to train?", "There's my favorite sparring partner.", "Keep walking. Round's over.", "Not today. I'm not doing this today.", "Hands up. You earned this one.", nullptr},
		{Ruiz, "Evening. Where are you coming from?", "Good to see a friendly face. Heard anything interesting?", "Is there a reason you're still standing here?", "Stay back. I'm calling this in.", "You really want to do this?", "Hands where I can see them. You know why."},
		{Hanley, "If it's paperwork, I'm on break.", "Hey, pal. Anything I should not be noticing today?", "My time costs money, and you're short.", "Whoa, whoa. I'm two years from a pension here.", "I was having such a quiet day.", "Bad news, pal. Unless you brought me some good news?"},
		{Priya, "Hello. You look tired. Are you drinking enough water?", "Oh good, you're in one piece. Sit, tell me everything.", "I'd rather not. Please lower your voice.", "Please don't. Please, just go.", nullptr, nullptr},
		{Tomas, "Oh. Sorry. Was I in your way?", "Hey! The gray one hatched. You have to see her.", "I can't talk. Sorry. I really can't.", "I don't have anything! Please, my birds need me!", nullptr, nullptr},
		{Joy, "Well, hello, honey. What's the story?", "Sit down, honey. You will not believe what I heard.", "The bar's closed for you, honey.", "Honey, I don't want any part of this.", "Wrong woman, honey.", nullptr},
		{Sal, "Lower your voice, and we can talk.", "My friend. Those shoes are getting better.", "I don't believe we have anything to discuss.", "Let's all be reasonable here.", "I asked you nicely once.", nullptr},
		{Nix, "What? You looking at something?", "Yo! Tell me you've got a car. Tell me it's fast.", "You're boring me. Bye.", "Nope. Nope. I'm gone.", "Say it again! Come on, say it again!", nullptr},
		{Walt, "Mm. Weather's turning.", "Pull up a chair. They were biting this morning.", "Fish don't talk, and today neither do I.", "I'm too old for this. Leave me be.", nullptr, nullptr},
	};
	for (const Script& Own : Scripts)
	{
		std::map<Reaction, std::string>& Lines = World.FindNpc(Own.Who)->Lines;
		const auto Set = [&Lines](Reaction Mood, const char* Text) { if (Text) { Lines[Mood] = Text; } };
		Set(Reaction::Normal, Own.Normal);
		Set(Reaction::Friendly, Own.Friendly);
		Set(Reaction::Refuse, Own.Refuse);
		Set(Reaction::Flee, Own.Flee);
		Set(Reaction::Fight, Own.Fight);
		Set(Reaction::Arrest, Own.Arrest);
	}
	AddTownsfolk(World);
}
}
