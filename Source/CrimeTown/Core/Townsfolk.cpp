// The rest of the people you meet downtown: who runs the shops, who drinks where, and who has something to hide. All of them are made up.
// Their hours are in Duties() and Habits in TownRoutine.cpp, and what they say in their own words is in TownVoices.cpp.
#include "StarterTown.h"
#include <algorithm>

namespace Town
{
namespace
{
constexpr int AtMotel = -1, NoRoof = -2;

struct Folk
{
	const char* Name;
	Role Job;
	int Age;
	bool Woman;
	int Duty;  // index into Duties()
	int Home;  // people with the same number live together
	Traits Personality;
	const char* Likes;
	const char* Dislikes;
	const char* Goal;
	const char* GoalNews;
	const char* NextGoal;
	const char* Backstory;
	const char* Secret;
	int Worth;
	const char* Voice;
	const char* Normal;
	const char* Friendly;
	const char* Refuse;
	const char* Flee;
	const char* Fight; // null for people who never would
};

const Folk Folks[] = {
	{"Colton Reyes", Role::Clerk, 22, false, 1, 0, {0.4f, 0.3f, 0.6f, 0.6f}, "skateboarding", "double shifts", "move to a city with a real skate park", "Colton Reyes finally put a deposit down on a place out of town.", "come home for the holidays with good stories",
		"Colton broke his wrist the summer he was going to turn pro, and took the evening shift while it healed. That was three years ago.", "Colton lets Nix walk out with whatever he likes, because Nix once saw him asleep in the stockroom.", 90, "easygoing and a bit sleepy, says 'no worries' a lot",
		"Hey. Bags are extra, but honestly, just take one.", "Oh hey, it's you. Slow night. Stay a while.", "I'm supposed to say we're closed. So. We're closed.", "Take it, take whatever, I just work here!", nullptr},
	{"Officer Vang", Role::Cop, 29, true, 5, 1, {0.7f, 0.2f, 0.8f, 0.8f}, "crime novels", "being called kid", "earn a day shift", "Officer Vang is off the night shift at last.", "train the next one who gets stuck with nights",
		"Vang was first in her class at the academy, and got the night shift anyway. She walks it instead of driving.", "Vang froze during her first armed call. Ruiz covered for her, and it isn't in the report.", 220, "polite and precise, with dry little jokes at three in the morning",
		"Late night for a walk. Everything all right?", "There's a friendly face. You'd be amazed how rare that is at this hour.", "Move along, please. I won't say it twice.", "Dispatch, I need somebody here now.", "Stop. Right there. I mean it."},
	{"Bernadette Kowalczyk", Role::Civilian, 58, true, 10, 2, {0.7f, 0.6f, 0.8f, 0.8f}, "strong coffee", "people who don't finish their plate", "pass the diner on to somebody who'll keep the pie recipe", "Bernadette Kowalczyk found somebody to take over the diner, pie and all.", "sleep past five for once",
		"Bernadette has opened the diner at five every morning for twenty-six years, and has missed it twice: once for a funeral and once for a blizzard.", "The famous pie crust comes frozen, off a truck from another state.", 160, "loud and motherly, gives orders like she's calling out plates",
		"Sit anywhere. Not there, that's Walt's.", "There you are! You're too thin. Sit.", "Kitchen's closed to you. You know what you did.", "Out! Out the back, everybody, go!", "I've got a skillet and I've had a long week."},
	{"Shawna Tully", Role::Civilian, 31, true, 11, 3, {0.5f, 0.5f, 0.7f, 0.6f}, "karaoke", "finger snapping", "save enough to go back to school", "Shawna Tully got into the technical college.", "be the first in the family with a diploma on the wall",
		"Shawna came through town on a bus nine years ago, ran out of money at the diner, and got handed an apron.", "Shawna is still married to a man in another state who thinks she's dead.", 260, "quick and wry, balances three conversations at once",
		"Coffee? You look like coffee.", "Hey, trouble. The usual?", "Section's full, hon. It'll be full tomorrow too.", "I'm not getting paid enough for this. Bye!", nullptr},
	{"Tyrell Banks", Role::Civilian, 24, false, 12, 4, {0.6f, 0.4f, 0.8f, 0.7f}, "hot sauce", "cold fries", "open a food truck", "Tyrell Banks bought a food truck.", "park it somewhere with a line around the block",
		"Tyrell learned to cook from his grandmother and learned the burger place's menu in one afternoon. He has been improving it without asking ever since.", "Tyrell runs a poker game in the burger place's kitchen after closing, and the owner has no idea.", 110, "cheerful and hungry-sounding, describes everything as food",
		"Order up! Oh, you haven't ordered. What'll it be?", "My favorite taste tester! I've got a new sauce.", "Grill's off. For you, anyway.", "Nope, nope, nope, not over a burger!", "You want to do this? In my kitchen?"},
	{"Gordon Pruss", Role::Civilian, 55, false, 13, 5, {0.3f, 0.5f, 0.4f, 0.3f}, "golf", "questions about fees", "retire to somewhere with a golf course", "Gordon Pruss is retiring from the bank with a very nice watch.", "learn to putt",
		"Gordon started as a teller and has approved or refused half the mortgages in town. People remember which.", "Gordon has been moving small sums out of accounts nobody has touched in years.", 480, "smooth and careful, never answers yes or no",
		"Good day. Do you have an account with us?", "Ah, one of our valued customers. How's the balance?", "I'm afraid that won't be possible.", "The vault is on a timer! I can't open it, I swear!", nullptr},
	{"Annika Solberg", Role::Civilian, 28, true, 14, 6, {0.4f, 0.2f, 0.7f, 0.9f}, "cross-country skiing", "loose change", "ski the big race in under three hours", "Annika Solberg beat three hours in the big ski race.", "do it again, faster",
		"Annika counts other people's money all day and skis all winter. She says both are about rhythm.", "Annika noticed the missing money at the bank a month ago, and is afraid to say who took it.", 140, "bright and exact, counts under her breath",
		"Next, please. Oh, it's just you. Hi.", "Hi! You always have the good stories.", "I'm sorry, this window's closed.", "Please, there's a button, I have to press the button!", nullptr},
	{"Lyle Haverkamp", Role::Civilian, 64, false, 15, 7, {0.3f, 0.2f, 0.6f, 0.4f}, "recliners", "bargain hunters", "sell one last big order", "Lyle Haverkamp sold a whole houseful of furniture in one go.", "try out every recliner in the store",
		"Lyle can tell what kind of couch you'll buy by how you walk in. He's wrong about half the time and never admits it.", "Lyle sleeps in the store some nights, since his wife changed the locks.", 130, "a salesman to the bone, every sentence is a pitch",
		"Go on, sit in it. That's how they get you.", "My favorite customer! Have you thought about a sectional?", "Display only. All of it.", "Take the lamp! It's a very good lamp!", nullptr},
	{"Dolores Quist", Role::Civilian, 67, true, 16, 8, {0.5f, 0.3f, 0.8f, 0.9f}, "a good find", "people who haggle over charity", "find the owner of a lost wedding ring", "Dolores Quist found the owner of that lost wedding ring.", "write down every story that came in with the donations",
		"Dolores taught third grade to half the town. She runs the thrift store the same way, with gold stars for good donations.", "Dolores finds things in the donated coats sometimes, and once it was four thousand dollars. She kept it.", 170, "a patient teacher, corrects your grammar kindly",
		"Wipe your feet, dear. There we are.", "Oh, good, it's you. I set something aside.", "I expected better of you. We're closed.", "Goodness! Children, line up! Oh. Run, I mean run!", nullptr},
	{"Simone Achterberg", Role::Civilian, 39, true, 17, 9, {0.5f, 0.6f, 0.4f, 0.5f}, "tailored coats", "sweatpants", "design something people wear outside this county", "Simone Achterberg's coats are selling in the city.", "open a second shop",
		"Simone worked in fashion in a big city for eleven years. She tells people she came back for the quiet.", "Simone was fired in the city for selling copies with real labels sewn in, and some of them are on her racks right now.", 230, "elegant and a little cutting, looks you over first",
		"Hm. We can fix this. Turn around.", "Now that is an improvement. Come in.", "We don't have anything in your size. Or your manner.", "Not the coats! Go, go!", nullptr},
	{"Amos Freeman", Role::Civilian, 61, false, 18, 10, {0.6f, 0.2f, 0.8f, 0.7f}, "checkers", "a rushed haircut", "win the county checkers title", "Amos Freeman is the county checkers champion.", "teach somebody to beat him",
		"Amos has cut hair in the same chair for thirty-five years. Mayors, farmers and two men he later read about in the paper.", "Amos hid a man from the police in his back room for a week, long ago, and never told a soul who it was.", 150, "unhurried and warm, tells you a story while he works",
		"Have a seat. No hurry in here.", "Well now! I was just telling somebody about you.", "Chair's taken. It's going to be taken.", "Easy now. I'm an old man with scissors, let's both be calm.", nullptr},
	{"Crystal Dombrowski", Role::Civilian, 36, true, 19, 11, {0.8f, 0.6f, 0.6f, 0.4f}, "a clean break", "sore losers", "buy the pool hall outright", "Crystal Dombrowski owns the pool hall now.", "put in better lights",
		"Crystal paid her way through two years of college at the pool table, and quit when the tables started paying better.", "Crystal takes bets on everything, and Dominic holds the money.", 210, "sharp and amused, talks like she already knows your next shot",
		"Quarters are at the bar. Don't lean on the table.", "Rack 'em. I'll go easy on you. I won't.", "Table's closed. Cash out and go.", "Everybody out the back. Now.", "You picked the one room in town where I've got a stick."},
	{"Mick Donahue", Role::Civilian, 49, false, 20, 12, {0.8f, 0.7f, 0.9f, 0.6f}, "hockey", "people who won't go home", "see the home team win one more title", "Mick Donahue's team won the title. Drinks were half price for a week.", "stay open long enough to see another",
		"Mick played two seasons of minor league hockey, and has the nose to prove it. The bar was his father's.", "Mick waters the whiskey after eleven, when nobody can tell.", 120, "gruff and loyal, everything's a hockey story",
		"What'll it be? And don't say something with fruit in it.", "Pull up a stool. First one's on the house. Don't tell anybody.", "You've had enough. You had enough before you walked in.", "Lights are on! Bar's closed! Everybody out!", "Gloves off, then."},
	{"Felix Aumann", Role::Civilian, 23, false, 21, 13, {0.3f, 0.2f, 0.6f, 0.8f}, "old monster movies", "people who talk during the film", "shoot a movie of his own on 5th Avenue", "Felix Aumann is showing his own movie this week.", "make the sequel nobody asked for",
		"Felix has seen every film the theater has shown since he was nine, most of them from the booth where his uncle worked.", "Felix films people on the street from the projection booth window. It's for a documentary, he says.", 140, "quick and nerdy, compares life to movies",
		"The seven o'clock's a good one. The nine o'clock's a lesson.", "Hey! Best seat in the house, row six, I saved it.", "Sold out. Tragically. Forever.", "This is the part where the usher dies first!", nullptr},
	{"Devin Stroup", Role::Civilian, 21, false, 22, 4, {0.3f, 0.3f, 0.6f, 0.5f}, "high scores", "sticky joysticks", "build a game people line up for", "Devin Stroup finished building his own arcade game.", "beat it",
		"Devin fixes the machines with parts from other machines. The arcade has eleven games and enough parts for about nine.", "Devin sells weed out of the change booth.", 110, "distracted and jokey, half his mind on a game",
		"Token machine's jammed. Kick it. No, lower.", "Player two has entered! What's up?", "Game over, man. Door's that way.", "I'm out of lives, I'm out of lives!", nullptr},
	{"Vivian Thorne", Role::Civilian, 70, true, 23, 14, {0.7f, 0.3f, 0.3f, 0.2f}, "silver with a history", "receipts", "find the missing half of a very old necklace", "Vivian Thorne found the other half of that necklace.", "never say where",
		"Vivian has buried three husbands and kept all their furniture. The shop started as a way to make room.", "Half the silver in Vivian's shop was stolen, and she has always known it.", 340, "grand and gently mocking, calls everybody darling",
		"Look with your eyes, darling, not your hands.", "Darling! Have you brought me something interesting?", "I don't believe we have anything for you, darling.", "Take the clock, darling, it never worked.", nullptr},
	{"Armand Zadian", Role::Civilian, 52, false, 24, 15, {0.3f, 0.5f, 0.6f, 0.6f}, "opera", "fingerprints on glass", "make one piece worth keeping", "Armand Zadian made a ring he refuses to sell.", "find somebody to give it to",
		"Armand's family has set stones for five generations. He says this town has the best light for it, and the worst customers.", "Armand swapped the stone in a customer's ring for glass, and lives in fear that somebody will look closely.", 420, "formal and nervous, polishes things while he talks",
		"Please, don't lean on the case.", "Ah, good. Come, look at this in the light.", "I'm by appointment only. You don't have one.", "It's all insured! Take it, please, it's all insured!", nullptr},
	{"Lucia Marchetti", Role::Civilian, 44, true, 25, 16, {0.5f, 0.6f, 0.7f, 0.7f}, "peonies", "plastic flowers", "grow a rose nobody has seen before", "Lucia Marchetti grew a rose nobody has ever seen.", "name it after somebody",
		"Lucia knows who is in love, who is sorry and who has died, usually before the family does. It's all in the orders.", "The flowers Lucia takes to the jewelry store every Friday aren't an order. She and Armand have been seeing each other for a year.", 130, "warm and dramatic, reads meaning into everything",
		"For somebody special, or somebody angry?", "You! Smell this. Tell me that isn't heaven.", "I have nothing that says what you deserve.", "Madonna! Get away from me!", nullptr},
	{"Reggie Stroud", Role::Civilian, 47, false, 26, 17, {0.6f, 0.4f, 0.7f, 0.6f}, "first pressings", "scratched records", "get the band back together for one night", "Reggie Stroud's old band is playing one more night.", "find out who still has the van",
		"Reggie played bass in a band that had one song on the radio, for one summer. He still gets a check for it: eleven dollars a year.", "Reggie wrote that song's words with a man who never got credit, and that man still doesn't know what it earned.", 160, "mellow and musical, rates everything out of five",
		"Flip through, take your time. No dust, no rush.", "There he is, there she is, there they are. Got something you need to hear.", "Store's got a vibe, and you're killing it.", "Not the first pressings! Anything else!", nullptr},
	{"Yvette Lindholm", Role::Civilian, 41, true, 27, 18, {0.4f, 0.3f, 0.6f, 0.7f}, "lace", "cold feet", "sew a dress for her own wedding", "Yvette Lindholm is getting married, in a dress she made herself.", "stay out of the back room for a whole honeymoon",
		"Yvette has sewn about nine hundred wedding dresses and been engaged twice. The second dress is still in the back.", "Yvette told a bride the groom had called it off. He hadn't. She'd seen the bruises.", 180, "soft and precise, pins between her lips",
		"Hold still a moment. Oh, you're not here for a fitting.", "Come in, come in. Mind the pins.", "I'm fully booked. For years.", "Please, I have scissors, I don't want to use them!", nullptr},
	{"Tasha Beaumont", Role::Civilian, 35, true, 28, 19, {0.7f, 0.5f, 0.5f, 0.4f}, "other people's business", "box dye", "run the best chair in three counties", "Tasha Beaumont's salon got written up in the city paper.", "raise her prices",
		"Tasha has cut hair since she was sixteen. People tell her things in that chair they don't tell a priest.", "Tasha sells what she hears in the chair to Paige at the paper, twenty dollars a story.", 170, "fast and friendly, gossip in every breath",
		"Ooh, who did that to your hair? Sit down. Tell me everything.", "Baby! Sit, sit. You will not believe who was in here.", "Fully booked, baby. And so's my patience.", "Not my face, not my hands, I need my hands!", nullptr},
	{"Elaine Whitcomb", Role::Civilian, 46, true, 29, 20, {0.4f, 0.4f, 0.5f, 0.7f}, "marathons", "candy", "run a marathon in every state", "Elaine Whitcomb ran her fiftieth marathon.", "sit down",
		"Elaine set up her practice across from the candy store on purpose. She says it keeps the lights on.", "Elaine writes prescriptions for people who don't have a toothache, when they pay in cash.", 330, "brisk and cheerful, asks questions you can't answer",
		"When was your last cleaning? That's what I thought.", "Look at that smile! See? Flossing.", "I'm not taking new patients. Or old ones like you.", "The drugs are locked up, I don't have the key on me!", nullptr},
	{"Harriet Lund", Role::Civilian, 59, true, 30, 21, {0.6f, 0.3f, 0.7f, 0.9f}, "maps", "folded page corners", "save the library's old wing", "Harriet Lund raised the money to save the old wing of the library.", "fill it",
		"Harriet has read everything in the local history room, and corrected most of it in pencil.", "Harriet knows who drove the car in an old bank robbery. She found it in the archive and put the folder back.", 200, "quiet and very exact, with sudden mischief",
		"Can I help you find something? Or are you just warming up?", "I've put a book aside for you. Two, actually.", "I'll ask you to leave. Quietly.", "Please. There are books in here.", nullptr},
	{"Stuart Baines", Role::Civilian, 45, false, 31, 22, {0.3f, 0.3f, 0.6f, 0.7f}, "dogs", "porch steps", "walk the whole route without a bite", "Stuart Baines went a whole year without a dog bite.", "get a dog",
		"Stuart walks nine miles a day and knows every dog on them. He gets on with most.", "Stuart reads the postcards. Everybody's, every day. He has started answering some.", 120, "out of breath and chatty, always one foot ahead",
		"Can't stop. Well. I can stop for a minute.", "Hey there! Nothing for you today. That's good news, it's mostly bills.", "Neither rain nor snow, but you? No.", "It's just mail! It's just mail!", nullptr},
	{"Judith Falk", Role::Civilian, 56, true, 32, 23, {0.8f, 0.5f, 0.8f, 0.8f}, "a lost cause", "judges who golf", "win a case nobody thought she could", "Judith Falk won a case everyone had written off.", "take the next one",
		"Judith has defended four hundred people and says about sixty of them were innocent. She fought the same for all of them.", "Judith once let a client lie on the stand, and an innocent man went to prison for it.", 260, "tired and razor-sharp, talks like she's cross-examining",
		"If you've been arrested, stop talking. If you haven't, stay that way.", "Good, you're not in handcuffs. Walk with me.", "I'd advise you to leave.", "This is assault, and I will remember every word.", nullptr},
	{"Paige Holloway", Role::Civilian, 30, true, 33, 24, {0.9f, 0.4f, 0.3f, 0.6f}, "a second source", "no comment", "break a story the city papers have to copy", "Paige Holloway's story made the city papers.", "find out what they left out",
		"Paige came to town for a six-month job at the paper, and stayed because nobody would tell her why the last reporter quit.", "Paige has a photo of Sal handing Hanley an envelope, and is waiting for the right moment to print it.", 300, "quick and nosy, repeats your words back as a question",
		"Got a minute? What do you know that I don't?", "My best source! Off the record, how are you?", "No comment? Fine. I'll write that down.", "You're making a great story for me, you know that?", nullptr},
	{"Raymond Tull", Role::Civilian, 63, false, 34, 25, {0.6f, 0.2f, 0.9f, 0.8f}, "gospel records", "empty pews", "fix the church roof", "Raymond Tull got the church roof fixed.", "fill what's under it",
		"Raymond drove a bus for twenty years before he was called to preach. He says it's the same work: get everybody home.", "Raymond stopped believing two winters ago. He keeps preaching because people need it.", 190, "deep and gentle, leaves long pauses",
		"Good day to you. Heavy day, or a light one?", "There's a face I like to see. Walk a while with me.", "My door is open. Just not today, friend.", "I won't raise a hand to you. Please go.", nullptr},
	{"Earl Gentry", Role::Civilian, 55, false, Jobless, NoRoof, {0.6f, 0.4f, 0.8f, 0.8f}, "harmonica", "being looked through", "sleep in a bed that's his", "Earl Gentry has a place of his own, with a key.", "help the next one off the bench",
		"Earl built half the porches in this town before his back went, and then the house, and then everything else.", "Earl watched somebody bury something behind the library one night. He never said a word about it.", 60, "slow and courteous, tips a hat he isn't wearing",
		"Evening. Or morning. One of those.", "Hey, I saved you a spot on the bench.", "I don't want any trouble. Go on, now.", "I haven't got anything! Leave me be!", nullptr},
	{"Norm Stadler", Role::Civilian, 57, false, 35, 26, {0.6f, 0.4f, 0.7f, 0.9f}, "a cold morning", "milk prices", "hand the farm on with no debt", "Norm Stadler paid off the farm.", "take one day off",
		"Norm has milked cows twice a day since he was twelve. He took one vacation, and came home early.", "Norm signed the farm over to the bank last spring, and his sister Bernadette doesn't know.", 170, "plain and slow, measures everything in cows",
		"Yep.", "Well, look who's up before noon.", "Nope.", "Easy. Easy, now. Whoa.", "I've wrestled bigger than you before breakfast."},
	{"Gus Pelletier", Role::Civilian, 50, false, 36, 27, {0.7f, 0.7f, 0.7f, 0.6f}, "overtime pay", "the front office", "get through a year with nobody hurt", "Gus Pelletier's crew went a whole year without an accident.", "make it two",
		"Gus started at the castings plant sweeping floors. He has all his fingers, and calls that a career.", "Gus signed off on a safety check he never did, the week a man lost his hand.", 280, "loud from years of machine noise, blunt",
		"You looking for work, or are you in the way?", "Hey! There's somebody who'd last a week in my shop.", "Yard's closed. Beat it.", "All right, all right! Nobody's got to get hurt!", "I pour iron for a living, kid."},
	{"Wanda Kucera", Role::Civilian, 53, true, 37, 28, {0.6f, 0.4f, 0.7f, 0.6f}, "league night", "gutter balls", "bowl a perfect game", "Wanda Kucera bowled a perfect game.", "do it with somebody watching",
		"Wanda met her husband on lane six, and divorced him on lane nine.", "Wanda fixed the league final four years ago. It was for a good cause, mostly.", 110, "brassy and fun, a laugh you can hear from the street",
		"What size shoe? I'm kidding. Ten. You're a ten.", "Lane's yours, sweetheart. Try to keep it out of the gutter.", "League members only. You're not one.", "Somebody call somebody!", "I throw fourteen pounds for fun. Think it over."},
	{"Colleen Brandt", Role::Civilian, 48, true, 38, 27, {0.7f, 0.4f, 0.8f, 0.8f}, "silence", "waiting rooms", "get a second night nurse", "Colleen Brandt got the hospital a second night nurse.", "go home on time",
		"Colleen has worked every ward in the hospital, and married a man who keeps sending her patients.", "Colleen has been covering for a doctor who drinks.", 290, "calm and quick, sorts you by how bad it is",
		"Are you bleeding? No? Then you can wait.", "You're standing up. That's how I like you.", "Not unless it's an emergency. It isn't.", "Security! I need security!", nullptr},
	{"Hollis Grant", Role::Civilian, 34, false, 39, 29, {0.8f, 0.3f, 0.7f, 0.7f}, "black licorice", "sirens on a day off", "sleep through one whole night", "Hollis Grant slept through a whole night.", "do it twice in one week",
		"Hollis has been a paramedic for nine years. He remembers addresses, not names.", "Hollis takes pills from the ambulance to sleep.", 240, "flat and kind, jokes that go a shade too dark",
		"You breathing? Good. Then I'm off duty.", "Hey. Still in one piece. Nice work.", "Unless you're dying, no.", "Whoa! I patch people up, I don't do this!", nullptr},
	{"Dominic Varga", Role::Gangster, 38, false, Jobless, AtMotel, {0.8f, 0.6f, 0.4f, 0.2f}, "long odds", "Sal's prices", "take the pool hall crowd away from Sal", "Dominic Varga runs the back tables now, and Sal doesn't.", "find out what else Sal can't hold on to",
		"Dominic turned up two years ago with a good coat and no history, and has bought a round for everybody since.", "Dominic owes a great deal of money to people in another state, and this town is where he's hiding.", 380, "friendly and quick, always offers you odds",
		"I'll give you three to one you're lost.", "There's my good luck. Sit. What are we betting on?", "No bets today. Not with you.", "Everything's negotiable! Everything!", "Bad bet, friend."},
};

struct Bond2 { const char* A; const char* B; const char* AIsBs; const char* BIsAs; };
const Bond2 Bonds[] = {
	{"Mick Donahue", "Crystal Dombrowski", "brother", "sister"}, {"Norm Stadler", "Bernadette Kowalczyk", "brother", "sister"}, {"Gus Pelletier", "Colleen Brandt", "husband", "wife"},
	{"Tyrell Banks", "Devin Stroup", "roommate", "roommate"}, {"Colton Reyes", "Tyrell Banks", "friend", "friend"}, {"Colton Reyes", "Marcus Bell", "coworker", "coworker"},
	{"Officer Vang", "Officer Ruiz", "partner", "partner"}, {"Felix Aumann", "Devin Stroup", "friend", "friend"}, {"Tasha Beaumont", "Simone Achterberg", "friend", "friend"},
	{"Reggie Stroud", "Mick Donahue", "old bandmate", "old bandmate"}, {"Earl Gentry", "Raymond Tull", "friend", "friend"}, {"Hollis Grant", "Priya Nair", "friend", "friend"},
	{"Shawna Tully", "Bernadette Kowalczyk", "employee", "boss"}, {"Annika Solberg", "Gordon Pruss", "employee", "boss"}, {"Paige Holloway", "Judith Falk", "friend", "friend"},
	{"Harriet Lund", "Dolores Quist", "friend", "friend"}, {"Amos Freeman", "Walt Emmerich", "friend", "friend"}, {"Dee Bell", "Hollis Grant", "sparring partner", "sparring partner"},
};

struct Errand2 { const char* Giver; GigKind Kind; const char* Target; int Pay; const char* Text; };
const Errand2 Errands[] = {
	{"Bernadette Kowalczyk", GigKind::Deliver, "Earl Gentry", 35, "There's a hot plate here for Earl. He won't come in for it, so take it to him."},
	{"Vivian Thorne", GigKind::Deliver, "Dominic Varga", 90, "A little package for Dominic, darling. It rattles. Don't ask it why."},
	{"Vivian Thorne", GigKind::Scare, "Armand Zadian", 140, "Armand has been telling people where I buy my silver, darling. Do explain to him why he shouldn't."},
	{"Paige Holloway", GigKind::Deliver, "Judith Falk", 60, "Get this envelope to Judith Falk. If anybody asks, it's a birthday card."},
	{"Gordon Pruss", GigKind::Scare, "Paige Holloway", 200, "There's a reporter asking about old accounts. I would like her to lose interest."},
	{"Dominic Varga", GigKind::Scare, "Reggie Stroud", 130, "Reggie bet on a horse, and the horse did its part. Go remind him he has to do his."},
	{"Dominic Varga", GigKind::Deliver, "Crystal Dombrowski", 80, "Take this to Crystal. It's thick, it's sealed, and I counted it."},
	{"Dominic Varga", GigKind::Scare, "Nix", 150, "Nix tells people the back tables belong to Sal. Help him with his memory."},
	{"Mick Donahue", GigKind::Scare, "Dominic Varga", 170, "That Varga has his hooks in my sister. Tell him the bar's got a long memory, and so do I."},
	{"Lucia Marchetti", GigKind::Deliver, "Armand Zadian", 45, "These are for Armand. Don't say who. He'll know who."},
	{"Judith Falk", GigKind::Deliver, "Earl Gentry", 50, "Earl's hearing got moved. He has no phone, so hand him this. In his hand."},
	{"Simone Achterberg", GigKind::Deliver, "Yvette Lindholm", 40, "Six yards of silk for Yvette. If there's a spot on it, it's your spot."},
	{"Harriet Lund", GigKind::Deliver, "Walt Emmerich", 45, "Walt asked about an old newspaper. I made him a copy. Tell him nobody else has asked."},
	{"Tasha Beaumont", GigKind::Deliver, "Paige Holloway", 55, "Give Paige this, baby. It's just a little something I overheard."},
	{"Raymond Tull", GigKind::Deliver, "Tomas Vega", 40, "The church put a little together for Tomas. He'd never take it from me."},
	{"Gus Pelletier", GigKind::Deliver, "Colleen Brandt", 35, "My wife forgot her glasses. She'll say she didn't. Take them anyway."},
	{"Colton Reyes", GigKind::Deliver, "Felix Aumann", 35, "Felix left his camera bag in here. Drop it off? I'm stuck behind this counter till nine."},
	{"Officer Vang", GigKind::Deliver, "Officer Ruiz", 50, "Ruiz comes on when I go off, and we keep missing each other. Hand over these notes for me."},
	{"Shawna Tully", GigKind::Deliver, "Dolores Quist", 35, "I borrowed a coat from the thrift store for an interview. Take it back to Dolores before she counts."},
	{"Tyrell Banks", GigKind::Deliver, "Mick Donahue", 40, "Six wings, my new sauce. Take them to Mick and watch his face. I need to know."},
	{"Annika Solberg", GigKind::Deliver, "Judith Falk", 70, "Could you bring this to Judith Falk? It's only a question. Please don't let Mr. Pruss see it."},
	{"Lyle Haverkamp", GigKind::Deliver, "Amos Freeman", 40, "Fabric samples for Amos's waiting chairs. Tell him the green is a steal. The green is always a steal."},
	{"Dolores Quist", GigKind::Deliver, "Earl Gentry", 35, "A good winter coat came in, dear, and it's exactly Earl's size. Would you take it to him?"},
	{"Amos Freeman", GigKind::Deliver, "Walt Emmerich", 35, "Walt left his checkers here in the middle of a game. Tell him I remember where every piece was."},
	{"Crystal Dombrowski", GigKind::Scare, "Gordon Pruss", 160, "The man at the bank lost to me fair and square, and now he can't find his wallet. Help him look."},
	{"Felix Aumann", GigKind::Deliver, "Reggie Stroud", 40, "I need Reggie to score my movie. Give him this tape. Tell him it's a love story. With a swamp thing."},
	{"Devin Stroup", GigKind::Deliver, "Tyrell Banks", 45, "Take this to Tyrell. It's, uh, a spare part. For his stereo."},
	{"Armand Zadian", GigKind::Deliver, "Lucia Marchetti", 60, "A small box, for Lucia, at the flower shop. If anybody asks, it's a watch battery."},
	{"Yvette Lindholm", GigKind::Deliver, "Simone Achterberg", 40, "Simone lent me her good shears. Carry them point down, and don't run."},
	{"Elaine Whitcomb", GigKind::Deliver, "Hollis Grant", 75, "This is for Hollis Grant. It's a mouth guard. He grinds his teeth. That's all it is."},
	{"Stuart Baines", GigKind::Deliver, "Harriet Lund", 35, "I've got one letter left and two feet that quit an hour ago. It's for the librarian."},
	{"Reggie Stroud", GigKind::Deliver, "Marcus Bell", 40, "Marcus has been waiting on this soul record for a year. Go see somebody get happy."},
	{"Earl Gentry", GigKind::Deliver, "Raymond Tull", 20, "I fixed the pastor's pocket watch. It isn't much, but I pay what I owe. Take it to him?"},
	{"Norm Stadler", GigKind::Deliver, "Bernadette Kowalczyk", 40, "Cream for my sister. Don't shake it."},
	{"Wanda Kucera", GigKind::Deliver, "Gus Pelletier", 45, "Gus left his ball in lane nine. It weighs what he weighs. Good luck, sweetheart."},
	{"Colleen Brandt", GigKind::Deliver, "Priya Nair", 50, "Priya asked for my old exam notes. Give her these. Tell her to sleep first."},
	{"Hollis Grant", GigKind::Deliver, "Dee Bell", 40, "Hand wraps for Dee. The good kind. She hits like a car, and I'd rather not see her at work."},
};

// A house close enough to walk from, that nobody has yet.
int FreeHouse(const Sim& World, size_t& From)
{
	const std::vector<int> Near = HousesNearby();
	while (From < Near.size())
	{
		const int House = Near[From++];
		const bool bTaken = std::any_of(World.Npcs().begin(), World.Npcs().end(), [House](const Npc& Other) { return Other.House == House; })
			|| std::any_of(World.Players().begin(), World.Players().end(), [House](const Player& Human) { return Human.HomeHouse == House || Human.Inside == House; });
		if (!bTaken && !World.IsVacant(House)) { return House; }
	}
	return -1;
}
Npc* Named(Sim& World, const char* Name)
{
	for (const Npc& Person : World.Npcs()) { if (Person.Name == Name) { return World.FindNpc(Person.Id); } }
	return nullptr;
}

// What the pool would have rolled for them, chosen by hand. See TownPool.cpp for the lists.
struct Nature2 { const char* Name; std::initializer_list<Quirk> Quirks; std::initializer_list<const char*> Loves; Physique Looks; const char* Mark; };
void GiveNatures(Sim& World, const std::vector<std::string>& Fresh)
{
	const Nature2 List[] = {
		{"Colton Reyes", {Quirk::Daydreamer, Quirk::ThrillSeeker}, {"video games", "heavy metal"}, {176, 38, 24, 2, 1, 5, 0, -1}, nullptr},
		{"Officer Vang", {Quirk::HardWorker, Quirk::Tough}, {"mystery novels", "long runs"}, {165, 50, 26, 1, 0, 3, 10, -1}, nullptr},
		{"Bernadette Kowalczyk", {Quirk::Generous, Quirk::Stubborn}, {"baking", "canning pickles"}, {162, 40, 60, 0, 5, 0, 4, -1}, "flour on both sleeves"},
		{"Shawna Tully", {Quirk::Outgoing, Quirk::Joker}, {"country music", "soap operas"}, {168, 34, 38, 3, 0, 2, 1, -1}, nullptr},
		{"Tyrell Banks", {Quirk::HardWorker, Quirk::Cheerful}, {"hot sauce", "smoking meat"}, {182, 46, 34, 4, 0, 4, 7, -1}, nullptr},
		{"Gordon Pruss", {Quirk::Snob, Quirk::SelfFirst}, {"the news", "old coins"}, {179, 30, 55, 0, 5, 3, 5, -1}, "a gold tooth"},
		{"Annika Solberg", {Quirk::Honest, Quirk::HardWorker}, {"long runs", "knitting"}, {172, 48, 18, 0, 4, 4, 8, -1}, nullptr},
		{"Lyle Haverkamp", {Quirk::TakesItEasy, Quirk::Joker}, {"soap operas", "football on Sundays"}, {177, 26, 70, 0, 6, 3, 11, -1}, nullptr},
		{"Dolores Quist", {Quirk::SoftHeart, Quirk::Honest}, {"church bingo", "quilting"}, {158, 22, 45, 1, 6, 0, 6, -1}, "reading glasses on a cord"},
		{"Simone Achterberg", {Quirk::Snob, Quirk::BigSpender}, {"painting barns", "the news"}, {174, 30, 22, 1, 3, 1, 5, -1}, nullptr},
		{"Amos Freeman", {Quirk::Easygoing, Quirk::Honest}, {"chess by mail", "old records"}, {180, 34, 42, 5, 5, 4, 4, -1}, nullptr},
		{"Crystal Dombrowski", {Quirk::Fearless, Quirk::Sharp}, {"poker night", "motorcycles"}, {170, 44, 30, 0, 4, 3, 5, -1}, "a tattoo of an anchor"},
		{"Mick Donahue", {Quirk::Loyal, Quirk::HoldsGrudges}, {"football on Sundays", "brewing beer"}, {186, 56, 58, 0, 3, 3, 2, -1}, "a full beard"},
		{"Felix Aumann", {Quirk::Shy, Quirk::NightOwl}, {"horror movies", "model trains"}, {173, 22, 20, 0, 1, 5, 5, -1}, "thick glasses"},
		{"Devin Stroup", {Quirk::TakesItEasy, Quirk::NightOwl}, {"video games", "car stereos"}, {178, 26, 18, 1, 2, 1, 9, -1}, nullptr},
		{"Vivian Thorne", {Quirk::Liar, Quirk::Snob}, {"old coins", "local history"}, {163, 20, 24, 0, 6, 0, 6, -1}, "a silver bracelet"},
		{"Armand Zadian", {Quirk::Worrier, Quirk::NotLooking}, {"the news", "old coins"}, {171, 28, 46, 2, 0, 3, 10, -1}, "a mustache"},
		{"Lucia Marchetti", {Quirk::Romantic, Quirk::Hothead}, {"roses", "gardening"}, {161, 36, 44, 2, 0, 5, 2, -1}, nullptr},
		{"Reggie Stroud", {Quirk::NightOwl, Quirk::Forgiving}, {"old records", "playing the guitar"}, {183, 30, 32, 4, 0, 2, 7, -1}, nullptr},
		{"Yvette Lindholm", {Quirk::Romantic, Quirk::Worrier}, {"quilting", "soap operas"}, {167, 24, 36, 0, 4, 5, 8, -1}, nullptr},
		{"Tasha Beaumont", {Quirk::Gossip, Quirk::Outgoing}, {"true crime shows", "yard sales"}, {169, 34, 40, 5, 0, 4, 3, -1}, nullptr},
		{"Elaine Whitcomb", {Quirk::ByTheBook, Quirk::HardWorker}, {"long runs", "crosswords"}, {175, 46, 14, 1, 2, 3, 0, -1}, nullptr},
		{"Harriet Lund", {Quirk::Nosy, Quirk::SoftHeart}, {"local history", "mystery novels"}, {164, 24, 40, 4, 5, 0, 9, -1}, "reading glasses on a cord"},
		{"Stuart Baines", {Quirk::Easygoing, Quirk::LightSleeper}, {"dogs", "bird watching"}, {181, 40, 26, 1, 2, 3, 8, -1}, "a sunburned nose"},
		{"Judith Falk", {Quirk::Stubborn, Quirk::HardWorker}, {"crosswords", "town meetings"}, {168, 32, 34, 0, 5, 5, 5, -1}, nullptr},
		{"Paige Holloway", {Quirk::Nosy, Quirk::Fearless}, {"true crime shows", "the news"}, {166, 34, 24, 3, 0, 1, 1, -1}, "a pencil behind one ear"},
		{"Raymond Tull", {Quirk::SoftHeart, Quirk::Forgiving}, {"singing in the choir", "old records"}, {185, 38, 50, 5, 6, 0, 5, -1}, nullptr},
		{"Earl Gentry", {Quirk::Loner, Quirk::LightSleeper}, {"fixing radios", "stargazing"}, {174, 28, 16, 0, 5, 1, 11, -1}, "a full beard"},
		{"Norm Stadler", {Quirk::HardWorker, Quirk::Honest}, {"restoring tractors", "deer hunting"}, {178, 58, 40, 0, 5, 3, 2, -1}, "a green flannel shirt"},
		{"Gus Pelletier", {Quirk::Hothead, Quirk::Loyal}, {"old trucks", "bowling"}, {180, 60, 56, 0, 2, 4, 0, -1}, "hands like shovels"},
		{"Wanda Kucera", {Quirk::Cheerful, Quirk::BigEater}, {"bowling", "polka"}, {165, 38, 62, 0, 4, 0, 3, -1}, nullptr},
		{"Colleen Brandt", {Quirk::HardWorker, Quirk::HeavySleeper}, {"mystery novels", "cats"}, {169, 36, 34, 0, 3, 3, 8, -1}, nullptr},
		{"Hollis Grant", {Quirk::Fearless, Quirk::LightSleeper}, {"canoe trips", "lifting weights"}, {184, 56, 24, 3, 0, 4, 1, -1}, nullptr},
		{"Dominic Varga", {Quirk::SelfFirst, Quirk::Sharp, Quirk::MeanStreak}, {"poker night", "boxing on television"}, {177, 50, 30, 1, 0, 0, 5, -1}, "a scar through one eyebrow"},
	};
	for (const Nature2& Next : List)
	{
		if (std::find(Fresh.begin(), Fresh.end(), Next.Name) == Fresh.end()) { continue; }
		Physique Looks = Next.Looks;
		if (Next.Mark) { Looks.Mark = MarkCalled(Next.Mark); }
		Nature(World, Named(World, Next.Name)->Id, Next.Quirks, Next.Loves, Looks);
	}
}
}

void AddTownsfolk(Sim& World)
{
	size_t Search = 14; // the closest houses belong to families who are made up from the house number

	// The ten people the town started with get a home and a job too.
	struct Settler { const char* Name; int Duty; int Home; };
	static const Settler Settlers[] = {{"Marcus Bell", 0, 0}, {"Dee Bell", 2, 0}, {"Officer Ruiz", 3, 1}, {"Officer Hanley", 4, 2}, {"Priya Nair", 6, 3}, {"Tomas Vega", 7, 4},
		{"Joy Okafor", 8, AtMotel}, {"Sal Greco", Jobless, AtMotel}, {"Nix", 9, AtMotel}, {"Walt Emmerich", Jobless, AtMotel}};
	std::map<int, int> Shared;
	for (const Settler& Next : Settlers)
	{
		Npc* Person = Named(World, Next.Name);
		if (!Person || Person->Duty != NoDuty) { continue; }
		Person->Duty = Person->GoalDone && Person->Job != Role::Cop && Next.Duty >= 3 && Next.Duty <= 4 ? Jobless : Next.Duty; // Hanley may have retired by now
		Person->Lodger = Next.Home == AtMotel;
		if (Person->Lodger) { continue; }
		if (!Shared.count(Next.Home)) { Shared[Next.Home] = FreeHouse(World, Search); }
		Person->House = Shared[Next.Home];
	}

	Shared.clear();
	std::vector<std::string> Fresh;
	for (const Folk& Next : Folks)
	{
		if (Named(World, Next.Name)) { continue; }
		Npc Person;
		Person.Name = Next.Name;
		Person.Job = Person.NextJob = Next.Job;
		Person.Age = Next.Age;
		Person.Woman = Next.Woman;
		Person.Duty = Next.Duty;
		Person.Personality = Next.Personality;
		Person.Likes = Next.Likes; Person.Dislikes = Next.Dislikes;
		Person.Goal = Next.Goal; Person.GoalNews = Next.GoalNews; Person.NextGoal = Next.NextGoal;
		Person.Backstory = Next.Backstory; Person.Secret = Next.Secret; Person.SecretWorth = Next.Worth; Person.Voice = Next.Voice;
		const auto Say = [&Person](Reaction Mood, const char* Text) { if (Text) { Person.Lines[Mood] = Text; } };
		Say(Reaction::Normal, Next.Normal); Say(Reaction::Friendly, Next.Friendly); Say(Reaction::Refuse, Next.Refuse); Say(Reaction::Flee, Next.Flee); Say(Reaction::Fight, Next.Fight);
		if (Next.Job == Role::Cop) { Say(Reaction::Arrest, "You're under arrest. Slowly, please. It's been a long night."); }
		Person.Lodger = Next.Home == AtMotel;
		Person.Where = Person.Lodger ? Place::Motel : Place::City;
		if (Next.Home >= 0)
		{
			if (!Shared.count(Next.Home)) { Shared[Next.Home] = FreeHouse(World, Search); }
			Person.House = Shared[Next.Home];
		}
		World.AddNpc(Person);
		Fresh.push_back(Next.Name);
	}
	GiveNatures(World, Fresh);
	const auto IsFresh = [&Fresh](const char* Name) { return std::find(Fresh.begin(), Fresh.end(), Name) != Fresh.end(); };
	for (const Bond2& Next : Bonds)
	{
		const Npc* A = Named(World, Next.A);
		const Npc* B = Named(World, Next.B);
		if (A && B && (IsFresh(Next.A) || IsFresh(Next.B))) { World.SetTie(A->Id, B->Id, Next.AIsBs, Next.BIsAs); }
	}
	for (const Errand2& Next : Errands)
	{
		Npc* Giver = Named(World, Next.Giver);
		const Npc* Target = Named(World, Next.Target);
		if (!Giver || !Target || !IsFresh(Next.Giver)) { continue; }
		Gig Wanted;
		Wanted.Kind = Next.Kind; Wanted.Giver = Giver->Id; Wanted.Target = Target->Id; Wanted.Pay = Next.Pay; Wanted.Text = Next.Text;
		Giver->Work.push_back(Wanted);
	}
	// The street side. People find this out by asking somebody who trusts them.
	const auto Street = [&](const char* Name, int Sells, int Uses, const char* Tip)
	{
		Npc* Person = Named(World, Name);
		if (!Person || !IsFresh(Name)) { return; }
		Person->Sells = Sells;
		Person->Uses = Uses;
		if (const Npc* Seller = Tip ? Named(World, Tip) : nullptr) { Person->Tips.push_back(Seller->Id); }
	};
	const int Weed = static_cast<int>(Drug::Weed), Cocaine = static_cast<int>(Drug::Cocaine), Pills = static_cast<int>(Drug::Pills);
	Street("Devin Stroup", Weed, Weed, "Walt Emmerich");
	Street("Dominic Varga", Pills, -1, nullptr);
	Street("Hollis Grant", -1, Pills, "Dominic Varga");
	Street("Tyrell Banks", -1, Weed, "Devin Stroup");
	Street("Colton Reyes", -1, Weed, "Devin Stroup");
	Street("Felix Aumann", -1, Weed, "Devin Stroup");
	Street("Simone Achterberg", -1, Cocaine, "Sal Greco");
	Street("Gordon Pruss", -1, Cocaine, "Sal Greco");
	Street("Crystal Dombrowski", -1, -1, "Dominic Varga");
	Street("Reggie Stroud", -1, Weed, "Walt Emmerich");
	Street("Elaine Whitcomb", -1, -1, "Dominic Varga");

	std::vector<PersonId> Families;
	for (const Npc& Person : World.Npcs()) { if (Person.House >= 0 && Person.Duty == NoDuty) { Families.push_back(Person.Id); } }
	for (const PersonId Id : Families) { World.GiveDuty(Id); }
	World.SettlePlans();
}
}
