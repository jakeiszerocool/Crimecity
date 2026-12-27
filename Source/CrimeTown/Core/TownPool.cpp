// The pool itself, and the dice. Every trait changes something you can notice: see Bent. To add one, add it to the end of
// Quirk, add a row here, and add a line about it to the tests. The other lists are saved by position too, so add to their ends.
#include "TownPool.h"
#include "TownDice.h"
#include <algorithm>
#include <cctype>

namespace Town
{
namespace
{
// A run of throws from one seed.
struct Throws
{
	unsigned Seed;
	int Count = 0;
	explicit Throws(unsigned From) : Seed(From) {}
	unsigned Next() { return Luck::Scramble(static_cast<int>(Seed), Count++, 911u); }
	int Below(int Sides) { return static_cast<int>(Next() % static_cast<unsigned>(std::max(1, Sides))); }
	bool Chance(int Percent) { return Below(100) < Percent; }
	float Part() { return static_cast<float>(Next() % 1000u) / 999.f; }
	int Around(int Middle, int Spread) { return Middle + (Below(2 * Spread + 1) + Below(2 * Spread + 1) + Below(2 * Spread + 1)) / 3 - Spread; } // mostly near the middle
	// One of the numbers 0 to the end of the list, by weight. -1 if nothing has any.
	int ByWeight(const std::vector<int>& Weights)
	{
		int Total = 0;
		for (int Weight : Weights) { Total += std::max(0, Weight); }
		if (Total <= 0) { return -1; }
		int Left = Below(Total);
		for (size_t Index = 0; Index < Weights.size(); ++Index) { if (Left < std::max(0, Weights[Index])) { return static_cast<int>(Index); } Left -= std::max(0, Weights[Index]); }
		return -1;
	}
};
template <size_t Count> const char* OneOf(const char* const (&List)[Count], int Number) { return List[static_cast<size_t>(Number) % Count]; }
int Clip(int Value, int Low, int High) { return std::max(Low, std::min(High, Value)); }
float Clip01(float Value) { return std::max(0.05f, std::min(0.97f, Value)); }
std::string Raised(std::string Text) { if (!Text.empty()) { Text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Text[0]))); } return Text; }

// Pairs from different sides that would still make no sense together.
const std::pair<Quirk, Quirk> Clashes[] = {{Quirk::Loner, Quirk::Gossip}, {Quirk::Shy, Quirk::MeanStreak}, {Quirk::SelfFirst, Quirk::Generous}, {Quirk::SelfFirst, Quirk::SoftHeart}, {Quirk::MeanStreak, Quirk::Generous},
	{Quirk::MeanStreak, Quirk::Easygoing}, {Quirk::StickyFingers, Quirk::Honest}, {Quirk::StickyFingers, Quirk::ByTheBook}, {Quirk::Liar, Quirk::ByTheBook}, {Quirk::Homebody, Quirk::ThrillSeeker}, {Quirk::Timid, Quirk::ThrillSeeker},
	{Quirk::HoldsGrudges, Quirk::Easygoing}, {Quirk::Worrier, Quirk::Easygoing}, {Quirk::Worrier, Quirk::Fearless}, {Quirk::Timid, Quirk::Hothead}, {Quirk::Daydreamer, Quirk::Sharp}, {Quirk::Forgiving, Quirk::MeanStreak},
	{Quirk::Snob, Quirk::Shy}, {Quirk::Liar, Quirk::Gullible}, {Quirk::Nosy, Quirk::TightLipped}, {Quirk::Gloomy, Quirk::Easygoing}};

const char* const Women[] = {"Abby", "Adele", "Alma", "Annika", "Beth", "Bonnie", "Brenda", "Carol", "Celia", "Christa", "Clara", "Colleen", "Dana", "Darlene", "Delia", "Dolores", "Edith", "Elena", "Erin", "Esther",
	"Faye", "Fern", "Gail", "Ginny", "Greta", "Hannah", "Heidi", "Holly", "Ines", "Ingrid", "Irene", "Jackie", "Jenna", "Joanne", "Josie", "Judith", "Karin", "Kendra", "Kris", "Lacey", "Lena", "Leona", "Loretta", "Lucia",
	"Mabel", "Maren", "Marisol", "Maxine", "Meg", "Monica", "Nadine", "Noreen", "Opal", "Paula", "Peggy", "Phyllis", "Ramona", "Renee", "Rosa", "Roxanne", "Ruth", "Selma", "Shawna", "Sigrid", "Tanya", "Tess", "Thelma", "Trudy",
	"Val", "Vera", "Wanda", "Yolanda"};
const char* const Men[] = {"Alan", "Albert", "Amos", "Arlo", "Arne", "Barry", "Bernie", "Brett", "Calvin", "Carl", "Cesar", "Clyde", "Clint", "Curt", "Darrell", "Dean", "Dewey", "Doug", "Earl", "Eddie", "Elmer", "Evan",
	"Felix", "Floyd", "Garrett", "Gene", "Glen", "Gordon", "Hank", "Harvey", "Hector", "Howard", "Ivan", "Jerome", "Joel", "Karl", "Keith", "Kurt", "Lars", "Lester", "Lloyd", "Luke", "Marty", "Mateo", "Merle", "Milo", "Neil",
	"Norm", "Oscar", "Otto", "Pete", "Phil", "Ralph", "Randy", "Ray", "Rodney", "Ross", "Rudy", "Russ", "Sid", "Stan", "Sven", "Ted", "Travis", "Vern", "Vince", "Wade", "Warren", "Wendell", "Wes", "Willard", "Zane"};
const char* const Families[] = {"Aldrich", "Amundson", "Archer", "Bakken", "Barlow", "Beckett", "Bergman", "Birkholz", "Blaszak", "Brandt", "Calloway", "Cardoza", "Castillo", "Clausen", "Corbin", "Crandall", "Czarnecki", "Dahl",
	"Delgado", "Draeger", "Dufrane", "Ebert", "Eklund", "Engstrom", "Espinoza", "Fairbanks", "Fenner", "Fitch", "Forsberg", "Gallo", "Garrity", "Gerlach", "Grady", "Gunderson", "Haas", "Halvorsen", "Harlan", "Heller", "Hobbs",
	"Holmquist", "Ibsen", "Jankowski", "Jansen", "Kessler", "Kirby", "Klein", "Kowalke", "Krueger", "Lachance", "Landry", "Lindqvist", "Lomax", "Lund", "Maddox", "Marek", "Medina", "Mercer", "Moreau", "Murdock", "Nakai", "Nilsen",
	"Norwood", "Novak", "Oberlin", "Olmstead", "Ortega", "Paquette", "Pelkey", "Petrosky", "Pruitt", "Quist", "Rasmus", "Redfern", "Reinke", "Rhodes", "Salazar", "Sandoval", "Schramm", "Skogen", "Sorensen", "Stahl", "Strandberg",
	"Swenson", "Tillman", "Torres", "Ulrich", "Vance", "Vogel", "Wahl", "Wellnitz", "Whitfield", "Wieczorek", "Winslow", "Yates", "Zeller", "Zimmer"};

struct Peeve { const char* Text; Field Not; int Unless; }; // nobody hates what they love
const Peeve Peeves[] = {{"loud engines", Field::Motors, -1}, {"strangers at the door", Field::Count, static_cast<int>(Quirk::Outgoing)}, {"waste", Field::Count, static_cast<int>(Quirk::BigSpender)}, {"gossip", Field::Count, static_cast<int>(Quirk::Gossip)},
	{"people who are late", Field::Count, static_cast<int>(Quirk::TakesItEasy)}, {"people who don't wave back", Field::Count, static_cast<int>(Quirk::Loner)}, {"barking dogs", Field::Animals, -1}, {"slow drivers", Field::Count, static_cast<int>(Quirk::TakesItEasy)},
	{"fast drivers", Field::Motors, static_cast<int>(Quirk::ThrillSeeker)}, {"being talked down to", Field::Count, static_cast<int>(Quirk::Snob)}, {"winter", Field::Outdoors, -1}, {"mosquitoes", Field::Count, -1}, {"cheap tippers", Field::Count, static_cast<int>(Quirk::PennyPincher)},
	{"people who chew loudly", Field::Count, static_cast<int>(Quirk::BigEater)}, {"unfinished jobs", Field::Count, static_cast<int>(Quirk::TakesItEasy)}, {"small talk", Field::Count, static_cast<int>(Quirk::Outgoing)}, {"karaoke", Field::Music, -1}, {"telephones", Field::Count, -1},
	{"being told to smile", Field::Count, static_cast<int>(Quirk::Cheerful)}, {"litter", Field::Count, -1}, {"borrowed tools that never come back", Field::Count, -1}, {"early mornings", Field::Outdoors, -1}, {"know-it-alls", Field::Reading, -1}, {"crowds", Field::Sports, static_cast<int>(Quirk::Outgoing)},
	{"being rushed", Field::Count, -1}, {"paperwork", Field::Count, static_cast<int>(Quirk::ByTheBook)}, {"onions", Field::Kitchen, -1}, {"leaf blowers", Field::Home, -1}, {"liars", Field::Count, static_cast<int>(Quirk::Liar)}, {"the neighbors' rooster", Field::Animals, -1}};

struct History { const char* Text; int Youngest; }; // after their first name
const History Pasts[] = {{"grew up two streets over and never saw a reason to leave.", 21}, {"moved here for a job at a plant that closed a year later.", 28}, {"came back to town to look after a parent, and stayed.", 27}, {"met half the neighborhood at the county fair in one summer.", 21},
	{"worked nights at the hospital for ten years.", 34}, {"was the first in the family to finish high school.", 21}, {"lived in eleven towns before turning eighteen.", 21}, {"was state wrestling champion once, and still has the jacket.", 21}, {"came up here for one deer season and never went home.", 25},
	{"drove a school bus until the knees gave out.", 45}, {"nearly made it as a singer in Milwaukee.", 26}, {"spent six years in the army and doesn't bring it up.", 27}, {"lost the farm the year milk prices fell.", 40}, {"grew up over a tavern and could pour a beer at nine.", 21},
	{"was left at the altar in front of two hundred people.", 25}, {"built the house by hand, one paycheck at a time.", 42}, {"pulled two people out of a burning car on the highway.", 23}, {"spent a winter alone in a cabin to win a bet, and won.", 24}, {"used to play cards for a living.", 30}, {"dropped out of college with one semester left.", 23},
	{"was the voice of the morning farm report for years.", 38}, {"ran away with a carnival at seventeen and came back at nineteen.", 21}};

struct Hush { const char* Text; int Worth; int Needs; }; // Needs is a Quirk that makes it likelier, -1 for anybody, -2 for couples
const Hush Hushes[] = {{"is three payments behind on the house and hasn't told anyone.", 60, static_cast<int>(Quirk::BigSpender)}, {"lost most of the savings betting on football.", 80, static_cast<int>(Quirk::ThrillSeeker)}, {"has been secretly applying for jobs in another state.", 50, -1},
	{"backed into a parked car last winter and drove off.", 70, static_cast<int>(Quirk::Liar)}, {"hasn't filed taxes in four years.", 90, -1}, {"has a second phone that nobody at home knows about.", 110, -2}, {"never finished the degree that's framed on the wall.", 80, static_cast<int>(Quirk::Snob)},
	{"keeps a coffee can of cash buried behind the garage.", 60, static_cast<int>(Quirk::PennyPincher)}, {"writes the angry letters to the paper that nobody signs.", 40, static_cast<int>(Quirk::MeanStreak)}, {"has been stealing from the collection plate.", 120, static_cast<int>(Quirk::StickyFingers)},
	{"saw who set the lumber yard fire and never told a soul.", 90, static_cast<int>(Quirk::TightLipped)}, {"has a grown son in another state who doesn't know.", 100, -1}, {"told everybody it was cancer to get out of a debt. It wasn't.", 130, static_cast<int>(Quirk::Liar)},
	{"still drives without a license.", 50, static_cast<int>(Quirk::HatesPolice)}, {"is in love with a neighbor and hasn't said a word.", 45, static_cast<int>(Quirk::Shy)}, {"can't read, and has hidden it for a lifetime.", 60, -1}, {"cheats at the church bingo.", 40, static_cast<int>(Quirk::Sharp)},
	{"sold the family ring and says it was stolen.", 90, -2}};

const char* const Voices[] = {"friendly and chatty, with plenty of weather talk", "short and careful with strangers", "dry, hard to tell when it's meant seriously", "tired, always on the way somewhere", "slow and thoughtful, leaves long pauses", "quick, jumps from one subject to the next", "plain and direct"};
struct OwnVoice { Quirk Of; const char* Text; };
const OwnVoice QuirkVoices[] = {{Quirk::Joker, "dry, with a joke in most sentences"}, {Quirk::Hothead, "loud and quick, one word away from an argument"}, {Quirk::Shy, "quiet, half sentences, looks at the ground"}, {Quirk::Outgoing, "friendly and chatty, with plenty of weather talk"},
	{Quirk::Gossip, "leans in and lowers their voice, always knows something"}, {Quirk::Gloomy, "tired and flat, expects the worst"}, {Quirk::MeanStreak, "sharp, with a dig in every answer"}, {Quirk::Loner, "short and careful with strangers"}, {Quirk::Snob, "very correct, a little bored with you"},
	{Quirk::Worrier, "nervous, asks if you're sure"}, {Quirk::Cheerful, "bright and warm, laughs easily"}, {Quirk::Daydreamer, "slow, loses the thread and finds another one"}};

const char* const HairColors[] = {"black", "dark brown", "brown", "red", "blond", "gray", "white"};
const char* const WomenCuts[] = {"short", "long", "curly", "tied-back", "braided", "shoulder-length"};
const char* const MenCuts[] = {"short", "long", "curly", "thinning", "buzzed", "messy"};
struct Sign { const char* Text; bool bMen; int Youngest; };
const Sign Signs[] = {{"reading glasses on a cord", false, 45}, {"a blaze orange cap", false, 21}, {"a full beard", true, 24}, {"a mustache", true, 21}, {"a gap between the front teeth", false, 21}, {"freckles all over", false, 21}, {"a scar through one eyebrow", false, 21},
	{"thick glasses", false, 21}, {"a tattoo of an anchor", false, 21}, {"flour on both sleeves", false, 21}, {"a hearing aid", false, 55}, {"paint on the boots", false, 21}, {"a green flannel shirt", false, 21}, {"a silver bracelet", false, 21}, {"a cane", false, 62},
	{"a sunburned nose", false, 21}, {"hands like shovels", false, 28}, {"a gold tooth", false, 35}, {"a team jacket two sizes too big", false, 21}, {"a pencil behind one ear", false, 21},
	{"a boxer's nose", false, 21}, {"a very good suit", true, 40}, {"a feather stuck to one sleeve", false, 21}, {"a prison tattoo on one hand", false, 25}};
}

const QuirkFacts& FactsOf(Quirk What)
{
	static const QuirkFacts List[] = {
		{"Hothead", "loses their temper over nothing", 1, 10, {0.1f, 0.4f, 0.f, 0.f}, {{Bent::Insulted, 1.6f}}, "What are you looking at?", "Some idiot parked across my driveway. Again. That's how I am."},
		{"Easygoing", "lets most things slide", 1, 10, {0.f, -0.35f, 0.f, 0.f}, {{Bent::Insulted, 0.4f}, {Bent::Forgives, 2.f}}, "Hey there. No rush.", "No complaints. Sun came up, coffee was hot."},
		{"Fearless", "doesn't scare", 2, 7, {0.4f, 0.f, 0.f, 0.f}, {{Bent::Scares, 0.5f}}, "Yeah? What do you need?", "Never better. I went through the ice up to my waist once and I felt fine then, too."},
		{"Timid", "scares easily", 2, 9, {-0.4f, 0.f, 0.f, 0.f}, {{Bent::Scares, 1.5f}}, "Oh. Hi. You startled me.", "All right, I think. Did you hear that? Never mind."},
		{"Stubborn", "won't be pushed, or talked out of anything", 2, 9, {0.15f, 0.1f, 0.f, 0.f}, {{Bent::Scares, 0.75f}, {Bent::Haggles, 0.9f}}, "If you're selling something, the answer's no.", "Right, as usual. Nobody listens, but I'm right."},
		{"Honest", "can't tell a lie, even a kind one", 3, 9, {0.f, 0.f, 0.f, 0.4f}, {{Bent::Reports, 1.4f}}, "Hello. I'll be honest, I don't know who you are.", "Honestly? About a six out of ten."},
		{"Liar", "says whatever suits them", 3, 7, {0.f, 0.f, -0.1f, -0.45f}, {{Bent::Gossips, 1.4f}}, "Do I know you? I feel like I know you.", "Terrific. I just turned down a big job offer. Huge. Can't talk about it."},
		{"Loyal", "sticks by their people, no matter what", 4, 10, {0.f, 0.f, 0.35f, 0.f}, {{Bent::Forgives, 2.f}}, "Hi. You from around here?", "Good, as long as my people are good."},
		{"Out for themselves", "looks after number one", 4, 7, {0.f, 0.f, -0.45f, -0.15f}, {{Bent::Gives, 0.7f}, {Bent::Daring, 1.2f}}, "Make it quick. What's in it for me?", "I'm fine. Everybody else is their own problem."},
		{"Gossip", "can't keep anything to themselves", 5, 10, {0.f, 0.f, -0.1f, 0.f}, {{Bent::Gossips, 3.f}, {Bent::Opens, 1.4f}}, "Well, hello! Did you hear about the people on the corner?", "Oh, you know me. Ask me how everybody else is, that's more fun."},
		{"Tight-lipped", "never talks about other people", 5, 7, {0.f, 0.f, 0.15f, 0.f}, {{Bent::Gossips, 0.f}, {Bent::Opens, 0.6f}}, "Afternoon.", "Fine."},
		{"Outgoing", "talks to everybody", 6, 11, {0.05f, 0.f, 0.f, 0.f}, {{Bent::Warms, 1.6f}, {Bent::Lonely, 1.6f}}, "Hi! I don't think we've met. I meet everybody.", "Great, now that there's somebody to talk to!"},
		{"Loner", "would rather be left alone", 6, 8, {0.f, 0.f, 0.f, 0.f}, {{Bent::Warms, 0.6f}, {Bent::Lonely, 0.4f}, {Bent::Roams, 0.8f}}, "Can I help you?", "Fine. Quiet's good."},
		{"Shy", "takes a while to warm up", 6, 9, {-0.1f, -0.1f, 0.f, 0.f}, {{Bent::Warms, 0.7f}, {Bent::Opens, 0.8f}, {Bent::Flirts, 0.8f}}, "Um. Hello.", "Good. Um. Thanks for asking. Nobody asks."},
		{"Hard worker", "never sits down", 7, 10, {0.f, 0.f, 0.f, 0.05f}, {{Bent::Strives, 1.7f}, {Bent::Spends, 0.8f}}, "Hi. Talk while I work, all right?", "Busy, and that's how I like it."},
		{"Takes it easy", "will get to it tomorrow", 7, 9, {0.f, -0.1f, 0.f, 0.f}, {{Bent::Strives, 0.5f}, {Bent::Holds, 0.95f}}, "Pull up a step. I'm not going anywhere.", "Rested. I'm very good at rested."},
		{"Penny pincher", "counts every cent", 8, 8, {0.f, 0.f, 0.f, 0.f}, {{Bent::Spends, 0.6f}, {Bent::Haggles, 0.8f}, {Bent::Gives, 0.7f}}, "I'm not buying anything.", "Did you see what they want for eggs now? That's how I am."},
		{"Big spender", "money burns a hole in their pocket", 8, 8, {0.05f, 0.f, 0.f, 0.f}, {{Bent::Spends, 1.7f}, {Bent::Haggles, 1.15f}, {Bent::Gives, 1.2f}}, "Hey! Like the jacket? Brand new.", "Broke till Friday, but look at these boots."},
		{"Generous", "gives more than they can spare", 8, 8, {0.f, -0.05f, 0.1f, 0.1f}, {{Bent::Gives, 1.6f}, {Bent::Warms, 1.2f}}, "Hi there. You need anything?", "I'm good. Are you good? You look thin."},
		{"Cheerful", "sees the good in everything", 9, 10, {0.f, -0.1f, 0.f, 0.f}, {{Bent::Cheers, 1.8f}}, "Good to see you! Isn't it a day?", "Wonderful! I found a whole dollar in my coat."},
		{"Gloomy", "expects the worst", 9, 8, {0.f, 0.f, 0.f, 0.1f}, {{Bent::Cheers, 0.2f}, {Bent::Strives, 0.85f}}, "Oh. Hello. I suppose it's going to rain.", "It'll get worse before it gets better. Then it'll get worse."},
		{"Joker", "makes a joke of everything", 10, 9, {0.05f, -0.1f, 0.f, 0.f}, {{Bent::Cheers, 1.6f}, {Bent::Insulted, 0.8f}}, "Whatever it is, I didn't do it. Unless it was good.", "I'm like the bridge on Fifth. Still standing, nobody knows why."},
		{"Nosy", "watches the whole street from the window", 11, 9, {0.f, 0.f, 0.f, 0.05f}, {{Bent::Notices, 1.7f}, {Bent::Gossips, 1.5f}, {Bent::Reports, 1.2f}}, "I saw you go by yesterday. And this morning. Going somewhere?", "Fine. That blue car's been parked there since Tuesday, by the way."},
		{"Head in the clouds", "wouldn't notice a parade", 11, 8, {0.f, -0.1f, 0.f, 0.f}, {{Bent::Notices, 0.4f}, {Bent::Strives, 0.85f}}, "Hm? Oh. Have you been standing there long?", "What day is it? Then I'm good, I think."},
		{"Light sleeper", "wakes up when a leaf falls", 12, 7, {0.f, 0.05f, 0.f, 0.f}, {{Bent::Wakes, 2.6f}}, "Morning. Or is it? I've been up since three.", "I heard every car that went by last night. Eleven."},
		{"Heavy sleeper", "could sleep through a tornado", 12, 7, {0.f, 0.f, 0.f, 0.f}, {{Bent::Wakes, 0.2f}}, "Hey. Sorry, I just got up.", "Slept like a rock. There was a storm? What storm?"},
		{"Night owl", "is out till all hours", 13, 8, {0.05f, 0.f, 0.f, 0.f}, {{Bent::Roams, 1.8f}}, "Hey. It's a bit early for me.", "Ask me after dark. I'm better after dark."},
		{"Homebody", "is home whenever they can be", 13, 9, {-0.05f, 0.f, 0.f, 0.f}, {{Bent::Roams, 0.3f}, {Bent::Lonely, 0.8f}}, "Hi. I was just heading back in.", "I'll be better when I'm home with my shoes off."},
		{"Holds grudges", "never forgets who did what", 14, 8, {0.05f, 0.15f, 0.f, 0.f}, {{Bent::Insulted, 1.25f}}, "Do I know your family? I might have something against them.", "I still think about what that man said to me at the fair. In 1998."},
		{"Forgiving", "gives everybody a second chance", 14, 8, {0.f, -0.15f, 0.f, 0.f}, {{Bent::Forgives, 5.f}}, "Hi there. New faces are always welcome.", "Good. Life's too short to be anything else."},
		{"Romantic", "falls in love about once a month", 15, 9, {0.f, 0.f, 0.05f, 0.f}, {{Bent::Flirts, 1.4f}}, "Well, hello. I'd have remembered you.", "I think I'm in love. It could also be the coffee."},
		{"Not looking", "has no time for romance", 15, 7, {0.f, 0.f, 0.f, 0.f}, {{Bent::Flirts, 0.4f}, {Bent::Strives, 1.1f}}, "Hi. What can I do for you?", "Fine. On my own, on time and on budget."},
		{"Thrill seeker", "will try anything once", 16, 8, {0.25f, 0.1f, 0.f, -0.05f}, {{Bent::Daring, 1.6f}}, "Hey! You look like you know where something's happening.", "Bored out of my skull. Got any ideas? Bad ones are fine."},
		{"By the book", "follows every rule there is", 16, 9, {0.05f, 0.f, 0.f, 0.25f}, {{Bent::Reports, 1.7f}, {Bent::Daring, 0.5f}}, "Good day. You know there's no parking on this side, don't you?", "Everything's in order, thank you."},
		{"Won't talk to the police", "has had enough of the law", 16, 7, {0.05f, 0.05f, 0.f, -0.1f}, {{Bent::Reports, 0.15f}, {Bent::Daring, 1.25f}}, "You're not a cop, are you?", "Better than the last time a patrol car came down this street."},
		{"Sticky fingers", "picks up what isn't theirs", 17, 6, {0.05f, 0.f, 0.f, -0.35f}, {{Bent::Daring, 1.4f}, {Bent::Haggles, 1.1f}}, "Hey. Nice pockets. I mean, nice coat.", "Doing well. Things just seem to turn up."},
		{"Big eater", "is always hungry", 18, 9, {0.f, 0.f, 0.f, 0.f}, {{Bent::Hungry, 1.7f}, {Bent::Holds, 1.05f}}, "Hi. Do you smell that? Somebody's frying onions.", "Hungry. Ask me again after lunch, and I'll still be hungry."},
		{"Tough", "takes a beating and keeps standing", 19, 8, {0.15f, 0.f, 0.f, 0.f}, {{Bent::Holds, 1.3f}}, "Yeah.", "Cracked a rib last week. Walked it off."},
		{"Bruises easily", "always has something sprained", 19, 6, {-0.1f, 0.f, 0.f, 0.f}, {{Bent::Holds, 0.8f}}, "Careful, that's my bad shoulder.", "It's my back today. Yesterday it was the ankle."},
		{"Sharp", "can't be fooled about money", 20, 8, {0.f, 0.f, 0.f, 0.f}, {{Bent::Haggles, 0.85f}, {Bent::Notices, 1.25f}, {Bent::Strives, 1.15f}}, "Hello. Let me guess. You want something.", "Good. I found a mistake in the electric bill. Mine now."},
		{"Gullible", "believes anything they're told", 20, 7, {-0.05f, 0.f, 0.f, 0.f}, {{Bent::Haggles, 1.35f}, {Bent::Warms, 1.2f}}, "Hi! Are you the one with the good deal on siding?", "Great! I won a cruise. I only have to send them the fee."},
		{"Worrier", "always sees what could go wrong", 21, 10, {-0.15f, 0.f, 0.f, 0.05f}, {{Bent::Scares, 1.15f}, {Bent::Notices, 1.2f}, {Bent::Cheers, 0.7f}}, "Is something wrong? Did something happen?", "I keep thinking I left the stove on. Did I leave the stove on?"},
		{"Snob", "judges you by your clothes", 22, 6, {0.f, 0.05f, 0.f, 0.f}, {{Bent::Spends, 1.2f}, {Bent::Warms, 0.9f}}, "Yes? Is there something on your shirt?", "Quite well. One keeps up standards, even here."},
		{"Soft heart", "can't walk past somebody in trouble", 23, 10, {0.f, -0.1f, 0.1f, 0.05f}, {{Bent::Warms, 1.3f}, {Bent::Gives, 1.3f}}, "Hello, dear. Are you all right?", "I'm fine. It's that stray cat I'm worried about."},
		{"Mean streak", "enjoys watching people squirm", 23, 6, {0.1f, 0.2f, -0.15f, 0.f}, {{Bent::Cheers, 0.2f}, {Bent::Warms, 0.7f}, {Bent::Gives, 0.8f}}, "Did your mother dress you, or did you lose a bet?", "Better than you, by the look of it."}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Quirk::Count), "a row for every quirk");
	return List[static_cast<size_t>(What)];
}

bool Clash(Quirk A, Quirk B)
{
	if (A == B || FactsOf(A).Side == FactsOf(B).Side) { return true; }
	return std::any_of(std::begin(Clashes), std::end(Clashes), [&](const std::pair<Quirk, Quirk>& Next) { return (Next.first == A && Next.second == B) || (Next.first == B && Next.second == A); });
}

const std::vector<InterestFacts>& Interests()
{
	static const std::vector<InterestFacts> List = {
		{"ice fishing", Field::Outdoors, "You sit on a bucket on a frozen lake and nobody can call you. It's perfect.", "fishing buddy", "a fishing rod", 0},
		{"fly fishing", Field::Outdoors, "There's a bend in the river where the trout wait for you. I'm not telling you which.", "fishing buddy", "a fishing rod", 2},
		{"deer hunting", Field::Outdoors, "Opening day beats Christmas. Don't tell the family I said so.", "hunting buddy", nullptr, 4},
		{"bird watching", Field::Outdoors, "Saw a snowy owl in January. I stood there till I couldn't feel my face.", "bird watching friend", nullptr, 0},
		{"snowmobiles", Field::Motors, "Forty miles of trail and a full tank. That's church.", "riding buddy", nullptr, 3},
		{"canoe trips", Field::Outdoors, "Three days, one paddle, no phone. You come back a better person, and you smell awful.", "canoe partner", "a leather jacket", 8},
		{"mushroom hunting", Field::Outdoors, "There's a trick to it. The trick is not dying.", "mushroom hunting friend", nullptr, 0},
		{"camping", Field::Outdoors, "Everything tastes better when it's a little burned.", "camping buddy", "a leather jacket", 2},
		{"football on Sundays", Field::Sports, "I don't care who's getting married. Not during the game.", "football friend", "a television", 0},
		{"bowling", Field::Sports, "I rolled a 243 once. I was the only one there, but it counts.", "bowling teammate", nullptr, 4},
		{"softball", Field::Sports, "Second base, thirteen summers. I've got the knees to prove it.", "softball teammate", nullptr, 10},
		{"lifting weights", Field::Sports, "Pick it up, put it down, feel better. It isn't complicated.", "gym partner", nullptr, 32},
		{"long runs", Field::Sports, "Five miles before breakfast. The first four are terrible.", "running partner", "sunglasses", 6},
		{"boxing on television", Field::Sports, "They don't make heavyweights like they used to. I say that every fight.", "boxing friend", "a television", 0},
		{"curling", Field::Sports, "It's chess with brooms. You laugh, and then you can't stop watching.", "curling teammate", nullptr, 6},
		{"baseball cards", Field::Games, "Somewhere in this county there's a rookie card in somebody's attic. I'll find it.", "card trading friend", "a rare baseball card", 0},
		{"old coins", Field::Games, "Hold one from 1870 and think about who bought what with it.", "coin club friend", "an old coin", 0},
		{"poker night", Field::Games, "I never bluff. That was a bluff.", "poker buddy", nullptr, 0},
		{"cribbage", Field::Games, "Fifteen two, fifteen four, and there isn't any more. You play?", "cribbage partner", nullptr, 0},
		{"video games", Field::Games, "I'm ranked in the top four thousand in the world. Don't look impressed.", "gaming buddy", "a game console", -5},
		{"chess by mail", Field::Games, "One game has been going since 2011. I think he died, but it's his move.", "chess friend", nullptr, 0},
		{"crosswords", Field::Games, "Six letters, 'waste of time'. Don't you dare say it.", "crossword friend", nullptr, 0},
		{"church bingo", Field::Town, "It gets vicious. Somebody threw a dauber once.", "bingo friend", nullptr, 0},
		{"old trucks", Field::Motors, "A truck you can fix with a hammer is a truck you can trust.", "truck friend", "a car stereo", 6},
		{"stock car races", Field::Motors, "Third row, turn two. You go home with dirt in your teeth, and you're happy.", "racing buddy", "sunglasses", 0},
		{"motorcycles", Field::Motors, "Two wheels, no plan. Best map there is.", "riding buddy", "a leather jacket", 2},
		{"restoring tractors", Field::Motors, "She's a 1948. She doesn't run, but she's gorgeous.", "tractor club friend", "a power drill", 10},
		{"car stereos", Field::Motors, "If the mirrors aren't shaking, it isn't on.", "car friend", "a car stereo", 0},
		{"woodworking", Field::Making, "I'm making a rocking chair. It rocks sideways. I'm learning.", "workshop friend", "a power drill", 8},
		{"quilting", Field::Making, "Every square's a story. Some of them I can't tell you.", "quilting circle friend", nullptr, 0},
		{"knitting", Field::Making, "I've made nineteen scarves. I have one neck.", "knitting friend", nullptr, 0},
		{"painting barns", Field::Making, "Pictures of barns, not barns. People keep showing up with ladders.", "painting friend", "a painting", 0},
		{"welding sculptures", Field::Making, "There's a seven-foot chicken in my yard made of plow parts. That's me.", "welding friend", "a coil of copper wire", 14},
		{"model trains", Field::Making, "The whole town's in my basement at one to eighty-seven. You're in it.", "train club friend", "a coil of copper wire", 0},
		{"fixing radios", Field::Making, "Behind the static there's always somebody talking.", "radio friend", "a rebuilt radio", 0},
		{"country music", Field::Music, "Give me a sad song and a long road.", "music friend", "a car stereo", 0},
		{"polka", Field::Music, "Laugh all you want. You've never seen a room that happy.", "polka partner", nullptr, 3},
		{"playing the guitar", Field::Music, "Four chords, thirty years. I'm thinking of learning a fifth.", "bandmate", nullptr, 0},
		{"heavy metal", Field::Music, "It's very relaxing, if you listen right.", "concert buddy", "a car stereo", 0},
		{"singing in the choir", Field::Music, "I'm an alto. We hold the whole thing up and nobody ever notices.", "choir friend", nullptr, 0},
		{"old records", Field::Music, "You can hear the room they were standing in. You can't get that on a phone.", "record collecting friend", "a rebuilt radio", 0},
		{"gardening", Field::Home, "I grew a zucchini the size of a dog. Nobody would take it.", "gardening friend", "a shovel", 5},
		{"roses", Field::Home, "They know when you're in a hurry. They punish you for it.", "gardening friend", "a shovel", 2},
		{"a perfect lawn", Field::Home, "Two and a half inches, cut on the diagonal. Get off it, by the way.", "lawn care friend", "sunglasses", 4},
		{"fixing up the house", Field::Home, "It'll be done next year. It's been next year since I bought it.", "handyman friend", "a power drill", 9},
		{"yard sales", Field::Town, "I paid four dollars for a lamp worth nine. That's called winning.", "yard sale friend", "a silverware set", 0},
		{"dogs", Field::Animals, "People are fine. Dogs are better.", "dog park friend", nullptr, 0},
		{"cats", Field::Animals, "I have two. The paperwork says two.", "cat friend", nullptr, 0},
		{"horses", Field::Animals, "A horse will tell you exactly what kind of person you are.", "riding friend", "a leather jacket", 7},
		{"beekeeping", Field::Animals, "Forty thousand of them, and they all know their job. Wish I could say that about people.", "beekeeping friend", nullptr, 0},
		{"raising chickens", Field::Animals, "I name them after my cousins. It's uncanny.", "chicken keeping friend", nullptr, 0},
		{"mystery novels", Field::Reading, "It's always the doctor. Except once, and I'm still mad about it.", "book club friend", nullptr, 0},
		{"local history", Field::Reading, "This street burned down in 1893, and somebody still owes the fire department.", "history club friend", "an old coin", 0},
		{"the news", Field::Reading, "I read three papers before breakfast. I don't recommend it.", "coffee friend", "a laptop", 0},
		{"stargazing", Field::Reading, "On a cold night you can see the dust between the stars. Puts the electric bill in its place.", "stargazing friend", nullptr, 0},
		{"soap operas", Field::Screen, "She married his twin. She knows. She doesn't care.", "soap opera friend", "a television", 0},
		{"horror movies", Field::Screen, "Never go in the basement. I shout it every time.", "movie friend", "a television", 0},
		{"true crime shows", Field::Screen, "I'd get away with it. That's what I've learned. I'd absolutely get away with it.", "true crime friend", "a laptop", 0},
		{"baking", Field::Kitchen, "It's butter. Whatever you're wondering about, the answer's butter.", "baking friend", nullptr, 0},
		{"smoking meat", Field::Kitchen, "Fourteen hours, low and slow. You can't rush a brisket and you can't rush me.", "barbecue friend", "an axe", 4},
		{"hot sauce", Field::Kitchen, "I cried for an hour. Nine out of ten.", "hot sauce friend", nullptr, 0},
		{"brewing beer", Field::Kitchen, "The last batch only exploded a little.", "brewing buddy", nullptr, 0},
		{"canning pickles", Field::Kitchen, "I've got enough in the cellar to survive anything but boredom.", "canning friend", nullptr, 0},
		{"town meetings", Field::Town, "Everybody complains about the potholes. I'm the one with a map of them.", "committee friend", nullptr, 0}};
	return List;
}

const std::vector<TradeFacts>& Trades()
{
	static const std::vector<TradeFacts> List = {
		{"machinist at the castings plant", "I run a lathe at the castings plant. You could eat off my work, if you like iron.", 6, 15, 2, 4, 21, 64, 10, 14},
		{"night shift worker at the castings plant", "Night shift at the castings plant. I go in when you're sitting down to supper.", 20, 6, 1, 3, 21, 60, 5, 12},
		{"nurse at the hospital", "I'm a nurse. Twelve hours on my feet, and then somebody asks me about their elbow at the grocery store.", 7, 19, 2, 4, 24, 64, 8, 2},
		{"night nurse at the hospital", "I nurse the night shift. It's quiet until it really isn't.", 19, 7, 2, 4, 24, 60, 4, 2},
		{"lineman for the power company", "I climb poles. When your lights go out, I'm the one out there in it.", 7, 16, 2, 4, 21, 60, 6, 18},
		{"schoolteacher", "I teach seventh grade. Nothing scares me anymore.", 7, 16, 2, 4, 24, 66, 8, 0},
		{"school bus driver", "I drive the number nine bus. I know every kid in town, and what they did.", 6, 16, 1, 3, 25, 70, 5, 0},
		{"cook at the diner", "I cook at the diner. Eggs, mostly. I dream about eggs.", 5, 14, 1, 2, 21, 65, 7, 2},
		{"waiter at the supper club", "I wait tables at the supper club. Friday fish fry pays my rent.", 15, 23, 1, 2, 21, 60, 5, 0},
		{"bank teller", "I'm at the bank. I count other people's money all day, and then I go home and count mine. That goes faster.", 8, 17, 2, 3, 21, 66, 6, 0},
		{"loan officer", "I decide who gets a mortgage. People are very nice to me until they aren't.", 9, 17, 3, 5, 28, 66, 4, 0},
		{"clerk at the courthouse", "I file things at the courthouse. Marriages in one drawer, divorces in the next one down.", 8, 17, 2, 3, 22, 66, 5, 0},
		{"long-haul trucker", "I drive long haul. Home two nights, gone five. The dog likes me best.", 4, 21, 1, 3, 23, 66, 6, 6},
		{"logger", "I cut timber. You get up in the dark, and you try to come home with ten fingers.", 5, 15, 1, 3, 21, 58, 6, 24},
		{"sawyer at the lumber mill", "I'm at the lumber mill. You stop hearing it after a year. You stop hearing most things.", 6, 15, 1, 3, 21, 62, 6, 18},
		{"dairy farmer", "Cows don't know it's Sunday. Twice a day, every day, since I was six.", 4, 18, 2, 4, 21, 72, 6, 20},
		{"potato farmer", "Potatoes. You pray for rain, and then you pray for it to stop.", 5, 18, 2, 4, 21, 72, 5, 18},
		{"carpenter", "I build houses. I can't walk into a room without looking at the trim.", 7, 16, 2, 4, 21, 64, 8, 18},
		{"plumber", "I'm a plumber. It's a dirty job, and that's why I own a boat.", 7, 17, 3, 4, 22, 64, 5, 12},
		{"electrician", "I'm an electrician. I've only been thrown across a room twice.", 7, 16, 3, 4, 22, 64, 5, 8},
		{"mechanic", "I fix cars. When it makes that noise, turn the radio up. That's free advice.", 8, 17, 1, 3, 21, 64, 7, 12},
		{"hairdresser", "I cut hair. I'm also a therapist, a priest and a spy.", 9, 18, 1, 3, 21, 66, 5, 0},
		{"mail carrier", "I carry the mail. Eleven miles a day, and I know who gets what.", 7, 15, 2, 3, 21, 64, 5, 6},
		{"church secretary", "I run the church office. The pastor thinks he does.", 9, 14, 1, 3, 35, 74, 3, 0},
		{"dentist", "I'm a dentist. Go on, tell me you floss.", 8, 17, 4, 5, 29, 68, 3, 0},
		{"doctor", "I'm a doctor. Don't show me the rash. Everybody shows me the rash.", 7, 18, 5, 5, 31, 70, 3, 0},
		{"accountant", "I do people's taxes. You'd be amazed what they think is a farm.", 8, 17, 3, 5, 25, 70, 4, 0},
		{"insurance agent", "I sell insurance. You could slip on that step. I'm only saying.", 9, 17, 3, 4, 24, 68, 4, 0},
		{"landlord", "I own a few places around town. People call me when it leaks, and never when it doesn't.", 10, 15, 4, 5, 34, 76, 3, 0},
		{"bookkeeper who works from home", "I keep the books for three shops, from my kitchen table. In slippers.", 12, 13, 2, 3, 24, 72, 4, -2},
		{"home health aide", "I look after old folks in their homes. They pretend I'm company, and so do I.", 8, 16, 1, 2, 21, 64, 6, 2},
		{"janitor at the school", "I keep the school clean. You learn a lot about people from what they throw away.", 14, 23, 1, 2, 21, 68, 5, 6},
		{"bartender", "I tend bar. I've heard it all, twice, and louder the second time.", 16, 23, 1, 2, 21, 60, 5, 2},
		{"cashier at the grocery store", "I'm at the grocery store, register four. I can tell you who's on a diet and who's lying about it.", 9, 18, 1, 2, 21, 70, 8, 0},
		{"student at the technical college", "I'm at the technical college. I sleep between classes, and sometimes in them.", 8, 15, 1, 5, 21, 29, 7, 0},
		{"living off family money", "My grandfather made the money. I'm very good at the other part.", 12, 18, 5, 5, 21, 60, 3, -6},
		{"retired", "I'm retired. I've never been so busy, and I couldn't tell you with what.", 10, 13, 1, 5, 62, 90, 60, -8},
		{"retired teacher", "I taught in this town for thirty-four years. Half the police force can't spell, and I tried.", 10, 13, 2, 4, 64, 90, 14, -8},
		{"retired from the plant", "Forty years at the plant. They gave me a clock, so I could watch it.", 10, 14, 1, 3, 62, 90, 20, 0},
		{"out of work", "Between jobs. It's been a long between.", 11, 15, 1, 2, 21, 61, 9, 0},
		{"on disability", "I hurt my back at work, and that was that. The checks come, and the days are long.", 12, 14, 1, 2, 30, 61, 4, -14},
		{"owner of a little shop", "I've got my own shop now. Nobody tells me when to open. Everybody tells me when I should have.", 9, 18, 1, 5, 21, 90, 0, 0}}; // nobody starts out with this one
	return List;
}

const std::vector<AimFacts>& Aims()
{
	const auto Of = [](Quirk What) { return static_cast<int>(What); };
	static const std::vector<AimFacts> List = {
		{"pay off the house", " finally paid off the house.", 3, GoalFor::Workers, 2, 5, 30, 90, 12, GoalEnd::Nothing, Of(Quirk::PennyPincher)},
		{"get the kids through college", "'s youngest finished college.", 4, GoalFor::Couples, 2, 5, 42, 66, 9, GoalEnd::Nothing, Of(Quirk::Loyal)},
		{"fix up the garage", " finished the garage, after all these years.", 1, GoalFor::Anybody, 1, 4, 25, 90, 10, GoalEnd::Nothing, Of(Quirk::TakesItEasy)},
		{"buy a cabin on the lake", " bought a cabin on the lake.", 4, GoalFor::Anybody, 3, 5, 30, 72, 9, GoalEnd::Nothing, Of(Quirk::Loner)},
		{"get a promotion", " got the promotion.", 2, GoalFor::Workers, 1, 4, 21, 60, 12, GoalEnd::Richer, Of(Quirk::HardWorker)},
		{"sell the house and move south", " sold the house and moved south.", 4, GoalFor::Anybody, 2, 5, 50, 90, 7, GoalEnd::Leaves, Of(Quirk::Gloomy)},
		{"get out of this town", " packed up and left town.", 4, GoalFor::Singles, 1, 3, 21, 34, 6, GoalEnd::Leaves, Of(Quirk::ThrillSeeker)},
		{"find somebody to marry", " got married.", 3, GoalFor::Singles, 1, 5, 23, 66, 16, GoalEnd::Marries, Of(Quirk::Romantic)},
		{"get clean and stay that way", " has been clean for a month, and is telling everybody.", 3, GoalFor::Users, 1, 5, 21, 90, 40, GoalEnd::GetsClean, Of(Quirk::Worrier)},
		{"open a little shop", " signed a lease for a little shop.", 4, GoalFor::Anybody, 2, 4, 25, 62, 8, GoalEnd::OpensShop, Of(Quirk::Outgoing)},
		{"get out of debt", " paid the last of the debts.", 3, GoalFor::Anybody, 1, 3, 21, 80, 12, GoalEnd::Nothing, Of(Quirk::BigSpender)},
		{"join the police", " passed the exam and joined the police.", 4, GoalFor::Anybody, 1, 3, 21, 34, 4, GoalEnd::JoinsPolice, Of(Quirk::ByTheBook)},
		{"win a ribbon at the county fair", " took a blue ribbon at the county fair.", 2, GoalFor::Anybody, 1, 5, 21, 90, 9, GoalEnd::Nothing, Of(Quirk::Cheerful)},
		{"write a book", " finished the book. It has three hundred pages and a dog.", 3, GoalFor::Anybody, 1, 5, 25, 90, 6, GoalEnd::Nothing, Of(Quirk::Daydreamer)},
		{"lose thirty pounds", " lost thirty pounds.", 2, GoalFor::Anybody, 1, 5, 24, 75, 7, GoalEnd::Slims, Of(Quirk::BigEater)},
		{"learn to dance before the wedding", " danced at the wedding, and nobody got hurt.", 1, GoalFor::Anybody, 1, 5, 21, 80, 6, GoalEnd::Nothing, Of(Quirk::Shy)},
		{"catch the biggest pike in the county", " caught a forty-six inch pike. There are pictures.", 2, GoalFor::Anybody, 1, 5, 21, 90, 7, GoalEnd::Nothing, Of(Quirk::Stubborn)},
		{"see the ocean", " saw the ocean, and came home with a bag of sand.", 2, GoalFor::Anybody, 1, 3, 25, 90, 7, GoalEnd::Nothing, Of(Quirk::Homebody)},
		{"patch things up with a brother", " and a brother are speaking again, after nine years.", 2, GoalFor::Anybody, 1, 5, 30, 90, 7, GoalEnd::Nothing, Of(Quirk::Forgiving)},
		{"get even with an old boss", " got even with an old boss, and won't say how.", 2, GoalFor::Anybody, 1, 4, 24, 70, 5, GoalEnd::Nothing, Of(Quirk::HoldsGrudges)},
		{"start a food pantry", " opened a food pantry in the church basement.", 3, GoalFor::Anybody, 1, 5, 25, 85, 6, GoalEnd::Nothing, Of(Quirk::Generous)},
		{"run for the town council", " won a seat on the town council, by eleven votes.", 3, GoalFor::Anybody, 2, 5, 28, 78, 6, GoalEnd::Nothing, Of(Quirk::Nosy)},
		{"retire early", " retired early, and is already bored.", 4, GoalFor::Workers, 3, 5, 45, 61, 7, GoalEnd::Retires, Of(Quirk::TakesItEasy)},
		{"hit the jackpot, just once", " won four thousand dollars on a scratch ticket.", 3, GoalFor::Anybody, 1, 3, 21, 90, 6, GoalEnd::Richer, Of(Quirk::Gullible)},
		{"play one real show with a band", " played one real show. People clapped.", 2, GoalFor::Anybody, 1, 4, 21, 60, 6, GoalEnd::Nothing, Of(Quirk::Joker)},
		{"have the nicest house on the street", " has the nicest house on the street now. Ask anybody. Ask them, even.", 3, GoalFor::Anybody, 3, 5, 28, 80, 6, GoalEnd::Richer, Of(Quirk::Snob)}};
	return List;
}

const std::vector<ChoreFacts>& Chores()
{
	static const std::vector<ChoreFacts> List = {{"fix a leaking pipe", Task::FixPipes, 40}, {"paint the back room", Task::PaintWalls, 35}, {"lay a new kitchen floor", Task::LayFloor, 50}, {"hang some cabinets", Task::HangCabinets, 45},
		{"replace a dead outlet", Task::WireRoom, 40}, {"mend a fence", Task::MendFence, 30}, {"stack a load of firewood", Task::LoadLogs, 30}, {"patch the roof", Task::ShingleRoof, 55}};
	return List;
}

// The dice

std::string RollFirstName(unsigned Seed, bool bWoman) { return bWoman ? OneOf(Women, static_cast<int>(Seed % 9973u)) : OneOf(Men, static_cast<int>(Seed % 9973u)); }
std::string RollFamilyName(unsigned Seed) { return OneOf(Families, static_cast<int>(Seed % 9973u)); }

int RollAim(const Npc& Person, unsigned Seed, int Wealth, bool bCouple, int Except)
{
	Throws Dice(Seed);
	const bool bWorks = Person.Duty >= 0 || (Person.Trade >= 0 && std::string(Trades()[static_cast<size_t>(Person.Trade)].Title).find("retired") == std::string::npos && std::string(Trades()[static_cast<size_t>(Person.Trade)].Title).find("out of work") == std::string::npos
		&& std::string(Trades()[static_cast<size_t>(Person.Trade)].Title).find("disability") == std::string::npos);
	std::vector<int> Weights;
	for (const AimFacts& Next : Aims())
	{
		const bool bSuits = Next.For == GoalFor::Anybody || (Next.For == GoalFor::Couples && bCouple) || (Next.For == GoalFor::Singles && !bCouple) || (Next.For == GoalFor::Users && Person.Uses >= 0) || (Next.For == GoalFor::Workers && bWorks);
		const bool bFits = bSuits && Wealth >= Next.Poorest && Wealth <= Next.Richest && Person.Age >= Next.Youngest && Person.Age <= Next.Oldest;
		Weights.push_back(!bFits ? 0 : Next.Fits >= 0 && HasQuirk(Person, static_cast<Quirk>(Next.Fits)) ? Next.Common * 3 : Next.Common);
	}
	if (Except >= 0) { Weights[static_cast<size_t>(Except)] = 0; }
	if (Person.Job != Role::Civilian || Person.Uses >= 0 || HasQuirk(Person, Quirk::HatesPolice) || HasQuirk(Person, Quirk::StickyFingers)) { for (size_t Index = 0; Index < Weights.size(); ++Index) { if (Aims()[Index].End == GoalEnd::JoinsPolice) { Weights[Index] = 0; } } }
	if (Person.Job != Role::Civilian) { for (size_t Index = 0; Index < Weights.size(); ++Index) { if (Aims()[Index].End == GoalEnd::Leaves) { Weights[Index] = 0; } } }
	return Dice.ByWeight(Weights);
}

Npc RollPerson(const Mold& From)
{
	Throws Dice(From.Seed);
	Npc Out;
	Out.House = From.House;
	Out.Job = Out.NextJob = From.Job;
	const int Wealth = Clip(From.Wealth, 1, 5);
	const bool bWoman = From.Woman >= 0 ? From.Woman != 0 : Dice.Chance(50);
	Out.Woman = bWoman;
	const int Youngest = std::max(21, From.Youngest), Oldest = std::max(Youngest, From.Oldest);
	Out.Age = Youngest + Dice.Below(Oldest - Youngest + 1);
	const std::string RolledFirst = RollFirstName(Dice.Next(), bWoman), RolledFamily = RollFamilyName(Dice.Next()); // rolled either way, so a new name doesn't change the person
	const std::string First = From.First.empty() ? RolledFirst : From.First, Family = From.Family.empty() ? RolledFamily : From.Family;
	Out.Name = From.Job == Role::Cop ? "Officer " + Family : First + " " + Family;
	const std::string Called = From.Job == Role::Cop ? Family : First; // in stories about them
	const bool bUniform = From.Job == Role::Cop || From.Job == Role::Soldier;

	// What they do comes first, because the rest has to fit it: when they're home, what they can afford, how strong they are.
	if (From.Job == Role::Civilian)
	{
		std::vector<int> Weights;
		for (const TradeFacts& Next : Trades()) { Weights.push_back(Wealth >= Next.Poorest && Wealth <= Next.Richest && Out.Age >= Next.Youngest && Out.Age <= Next.Oldest ? Next.Common : 0); }
		Out.Trade = Dice.ByWeight(Weights);
	}

	// Two to four quirks, never two that contradict each other.
	const int Wanted = Dice.Chance(25) ? 2 : Dice.Chance(67) ? 3 : 4;
	for (int Turn = 0; Turn < Wanted; ++Turn)
	{
		std::vector<int> Weights;
		for (int Index = 0; Index < static_cast<int>(Quirk::Count); ++Index)
		{
			const Quirk Next = static_cast<Quirk>(Index);
			int Weight = FactsOf(Next).Common;
			for (int Has : Out.Quirks) { if (Clash(Next, static_cast<Quirk>(Has))) { Weight = 0; } }
			if (bUniform && (Next == Quirk::HatesPolice || Next == Quirk::Timid)) { Weight = 0; }
			if (bUniform && Next == Quirk::ByTheBook) { Weight *= 4; }
			if (From.Job == Role::Gangster && (Next == Quirk::ByTheBook || Next == Quirk::Honest || Next == Quirk::Timid)) { Weight = 0; }
			if (From.Job == Role::Gangster && (Next == Quirk::HatesPolice || Next == Quirk::ThrillSeeker || Next == Quirk::Liar)) { Weight *= 3; }
			Weights.push_back(Weight);
		}
		Out.Quirks.push_back(Dice.ByWeight(Weights));
	}
	std::sort(Out.Quirks.begin(), Out.Quirks.end());
	Out.Personality = {0.2f + 0.6f * Dice.Part(), 0.15f + 0.6f * Dice.Part(), 0.4f + 0.45f * Dice.Part(), 0.3f + 0.55f * Dice.Part()};
	if (bUniform) { Out.Personality.Bravery += 0.2f; Out.Personality.Honesty += 0.15f; }
	if (From.Job == Role::Gangster) { Out.Personality.Bravery += 0.25f; Out.Personality.Honesty -= 0.35f; }
	for (int Has : Out.Quirks)
	{
		const Traits& Push = FactsOf(static_cast<Quirk>(Has)).Push;
		Out.Personality.Bravery += Push.Bravery; Out.Personality.Temper += Push.Temper; Out.Personality.Loyalty += Push.Loyalty; Out.Personality.Honesty += Push.Honesty;
	}
	for (float* Value : {&Out.Personality.Bravery, &Out.Personality.Temper, &Out.Personality.Loyalty, &Out.Personality.Honesty}) { *Value = Clip01(*Value); }

	// Interests, each from a different corner of life.
	const int Loves = Dice.Chance(35) ? 3 : 2;
	while (static_cast<int>(Out.Interests.size()) < Loves)
	{
		std::vector<int> Weights;
		for (const InterestFacts& Next : Interests())
		{
			int Weight = 10;
			for (int Has : Out.Interests) { if (Interests()[static_cast<size_t>(Has)].Kind == Next.Kind) { Weight = 0; } }
			if (HasQuirk(Out, Quirk::Loner) && (Next.Kind == Field::Outdoors || Next.Kind == Field::Reading)) { Weight *= 2; }
			if (HasQuirk(Out, Quirk::Outgoing) && (Next.Kind == Field::Sports || Next.Kind == Field::Town)) { Weight *= 2; }
			if (HasQuirk(Out, Quirk::Homebody) && (Next.Kind == Field::Home || Next.Kind == Field::Kitchen || Next.Kind == Field::Screen)) { Weight *= 2; }
			if (HasQuirk(Out, Quirk::ThrillSeeker) && Next.Kind == Field::Motors) { Weight *= 2; }
			if (Out.Age > 60 && (Next.Muscle >= 10 || std::string(Next.Name) == "video games" || std::string(Next.Name) == "heavy metal")) { Weight /= 5; } // now and then it's a surprise
			Weights.push_back(Weight);
		}
		Out.Interests.push_back(Dice.ByWeight(Weights));
	}
	Out.Likes = InterestText(Out);
	{
		std::vector<int> Weights;
		for (const Peeve& Next : Peeves)
		{
			bool bFits = Next.Unless < 0 || !HasQuirk(Out, static_cast<Quirk>(Next.Unless));
			for (int Has : Out.Interests) { bFits = bFits && Interests()[static_cast<size_t>(Has)].Kind != Next.Not; }
			Weights.push_back(bFits ? 1 : 0);
		}
		Out.Dislikes = Peeves[std::max(0, Dice.ByWeight(Weights))].Text;
	}

	// What they take, before what they hope for: some of them hope to stop.
	const int Habit = bUniform ? 0 : HasQuirk(Out, Quirk::ByTheBook) ? 6 : HasQuirk(Out, Quirk::ThrillSeeker) ? 38 : 22;
	if (Dice.Chance(Habit)) { Out.Uses = Dice.Below(static_cast<int>(Drug::Count)); }
	if (From.Job == Role::Gangster || (From.Job == Role::Civilian && Out.Age < 55 && !HasQuirk(Out, Quirk::ByTheBook) && Dice.Chance(3))) { Out.Sells = Dice.Below(static_cast<int>(Drug::Count)); }

	Out.Aim = RollAim(Out, Dice.Next(), Wealth, From.bCouple, -1);
	if (Out.Aim >= 0)
	{
		Out.Goal = Aims()[static_cast<size_t>(Out.Aim)].Text;
		Out.GoalProgress = 0.7f * Dice.Part() * Dice.Part(); // some of them have been at it for years
	}

	{
		std::vector<int> Weights;
		for (const History& Next : Pasts) { Weights.push_back(Out.Age >= Next.Youngest ? 1 : 0); }
		Out.Backstory = Called + " " + Pasts[std::max(0, Dice.ByWeight(Weights))].Text;
		Weights.clear();
		for (const Hush& Next : Hushes) { Weights.push_back(Next.Needs == -2 ? (From.bCouple ? 2 : 0) : Next.Needs >= 0 && HasQuirk(Out, static_cast<Quirk>(Next.Needs)) ? 6 : 1); }
		const Hush& Kept = Hushes[std::max(0, Dice.ByWeight(Weights))];
		Out.Secret = Called + " " + Kept.Text;
		Out.SecretWorth = Kept.Worth * Wealth;
	}
	Out.Voice = OneOf(Voices, Dice.Below(1000));
	for (const OwnVoice& Next : QuirkVoices) { if (HasQuirk(Out, Next.Of)) { Out.Voice = Next.Text; break; } }

	// A body to go with it. Work and hobbies build it, food and years soften it.
	Physique& Looks = Out.Looks;
	Looks.Height = Clip(Dice.Around(bWoman ? 163 : 177, 20), bWoman ? 146 : 158, bWoman ? 188 : 206);
	int Muscle = Dice.Around(bWoman ? 34 : 42, 34) + (Out.Trade >= 0 ? Trades()[static_cast<size_t>(Out.Trade)].Muscle : 0) - std::max(0, Out.Age - 55) / 2;
	for (int Has : Out.Interests) { Muscle += Interests()[static_cast<size_t>(Has)].Muscle; }
	if (HasQuirk(Out, Quirk::Tough)) { Muscle += 14; }
	if (HasQuirk(Out, Quirk::Fragile)) { Muscle -= 12; }
	int Fat = Dice.Around(38, 42) + std::min(10, std::max(0, Out.Age - 30) / 3);
	if (HasQuirk(Out, Quirk::BigEater)) { Fat += 20; }
	if (HasQuirk(Out, Quirk::HardWorker)) { Fat -= 8; }
	if (HasQuirk(Out, Quirk::TakesItEasy)) { Fat += 10; }
	if (Out.Aim >= 0 && std::string(Aims()[static_cast<size_t>(Out.Aim)].Text).find("pounds") != std::string::npos) { Fat = std::max(Fat, 62); }
	Looks.Muscle = Clip(Muscle, 5, 98);
	Looks.Fat = Clip(Fat, 4, 98);
	Looks.Skin = Dice.ByWeight({34, 34, 12, 8, 7, 5});
	Looks.Hair = Looks.Skin >= 3 ? Dice.ByWeight({7, 3}) : Dice.ByWeight({14, 24, 28, 7, 27});
	if (Out.Age > 44 && Dice.Chance((Out.Age - 44) * 3)) { Looks.Hair = Out.Age > 66 && Dice.Chance(50) ? 6 : 5; }
	Looks.Cut = Dice.Below(static_cast<int>(sizeof(WomenCuts) / sizeof(WomenCuts[0])));
	if (!bWoman && Looks.Cut == 3 && Out.Age < 35) { Looks.Cut = 0; } // thinning can wait
	Looks.Shirt = Dice.Below(12);
	if (Dice.Chance(75))
	{
		std::vector<int> Weights;
		for (const Sign& Next : Signs) { Weights.push_back((Next.bMen && bWoman) || Out.Age < Next.Youngest ? 0 : 1); }
		Looks.Mark = Dice.ByWeight(Weights);
	}
	return Out;
}

// Reading a person

bool HasQuirk(const Npc& Person, Quirk What) { return std::find(Person.Quirks.begin(), Person.Quirks.end(), static_cast<int>(What)) != Person.Quirks.end(); }

float LeanOf(const Npc& Person, Bent What)
{
	float Out = 1.f;
	for (int Has : Person.Quirks) { for (const std::pair<Bent, float>& Next : FactsOf(static_cast<Quirk>(Has)).Bends) { if (Next.first == What) { Out *= Next.second; } } }
	return Out;
}

std::string BuildText(const Npc& Person)
{
	const Physique& Body = Person.Looks;
	const int Middle = Person.Woman ? 163 : 177;
	const bool bTall = Body.Height >= Middle + 8, bShort = Body.Height <= Middle - 8;
	const char* Shape = Body.Muscle >= 68 && Body.Fat >= 55 ? "built like a truck" : Body.Muscle >= 68 ? "muscular" : Body.Fat >= 78 ? "very heavy" : Body.Fat >= 60 ? "heavyset" : Body.Muscle >= 52 && Body.Fat < 40 ? "athletic"
		: Body.Fat >= 47 ? (bShort ? "stocky" : "solid") : Body.Fat < 20 && Body.Muscle < 34 ? "skinny" : Body.Fat < 30 ? "slim" : "";
	const std::string Size = bTall ? "tall" : bShort ? "short" : "";
	if (Size.empty() && !*Shape) { return "Medium build"; }
	return Raised(Size.empty() ? Shape : !*Shape ? Size : Size + " and " + Shape);
}

std::string LooksText(const Npc& Person)
{
	const Physique& Body = Person.Looks;
	const char* Cut = Person.Woman ? OneOf(WomenCuts, Body.Cut) : OneOf(MenCuts, Body.Cut);
	std::string Out = BuildText(Person) + ", with " + Cut + " " + OneOf(HairColors, Body.Hair) + " hair";
	if (Body.Mark >= 0 && Body.Mark < static_cast<int>(sizeof(Signs) / sizeof(Signs[0]))) { Out += std::string(" and ") + Signs[Body.Mark].Text; }
	return Out;
}

std::string InterestText(const Npc& Person)
{
	std::string Out;
	for (size_t Index = 0; Index < Person.Interests.size(); ++Index)
	{
		if (Index > 0) { Out += Index + 1 == Person.Interests.size() ? " and " : ", "; }
		Out += Interests()[static_cast<size_t>(Person.Interests[Index])].Name;
	}
	return Out;
}

std::string TradeText(const Npc& Person) { return Person.Trade < 0 ? std::string() : Raised(Trades()[static_cast<size_t>(Person.Trade)].Title); }

float PaceOf(const Npc& Person)
{
	const float Pace = 1.03f + 0.0015f * static_cast<float>(Person.Looks.Muscle - 40) - 0.0025f * static_cast<float>(std::max(0, Person.Looks.Fat - 35)) - 0.009f * static_cast<float>(std::max(0, Person.Age - 58));
	return std::min(1.12f, std::max(0.7f, Pace));
}

int InterestCalled(const char* Name)
{
	for (size_t Index = 0; Index < Interests().size(); ++Index) { if (std::string(Interests()[Index].Name) == Name) { return static_cast<int>(Index); } }
	return -1;
}
int MarkCalled(const char* Text)
{
	for (size_t Index = 0; Index < sizeof(Signs) / sizeof(Signs[0]); ++Index) { if (std::string(Signs[Index].Text) == Text) { return static_cast<int>(Index); } }
	return -1;
}
int TradeCalled(const char* Title)
{
	for (size_t Index = 0; Index < Trades().size(); ++Index) { if (std::string(Trades()[Index].Title) == Title) { return static_cast<int>(Index); } }
	return -1;
}

std::string WishText(const Npc& Person)
{
	const Wish& Next = Person.Wants;
	switch (static_cast<WishKind>(Next.Kind))
	{
	case WishKind::Lunch: return "somebody to have lunch with";
	case WishKind::Talk: return "somebody to talk to";
	case WishKind::Thing: return Things()[static_cast<size_t>(Next.What)].Name;
	case WishKind::Loan: return "to borrow $" + std::to_string(Next.Pay) + " for three days";
	case WishKind::Help: return std::string("a hand to ") + Chores()[static_cast<size_t>(Next.What)].Doing;
	default: return std::string();
	}
}

bool IsAround(const Npc& Person) { return Person.Alive && Person.Where != Place::Away; }
bool HasTitle(const std::string& Name)
{
	for (const char* Title : {"Officer ", "Deputy ", "Captain ", "Sergeant ", "Specialist "}) { if (Name.rfind(Title, 0) == 0) { return true; } }
	return false;
}
bool IsLaw(const Npc& Person) { return Person.Job == Role::Cop || Person.Job == Role::Soldier; }
}
