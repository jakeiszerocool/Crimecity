// What every mini-game is about: the words on the screen, the questions, and what goes where.
// To add one, give it a name in Task, a row in FactsOf, and for cards a case in Deal. The rules are in TownGames.cpp.
#include "TownDice.h"
#include <algorithm>

namespace Town
{
namespace
{
struct Quiz { const char* Ask; const char* Right; const char* Wrong[3]; };
struct Sorted { const char* Name; int Where; };

// Straight work

const char* const ShelfNames[] = {"Drinks", "Canned food", "Snacks", "Cleaning"};
const Sorted ShelfThings[] = {{"orange juice", 0}, {"root beer", 0}, {"bottled water", 0}, {"iced tea", 0}, {"canned peaches", 1}, {"baked beans", 1}, {"chicken soup", 1}, {"tuna", 1},
	{"potato chips", 2}, {"beef jerky", 2}, {"trail mix", 2}, {"pretzels", 2}, {"dish soap", 3}, {"bleach", 3}, {"sponges", 3}, {"paper towels", 3}};
const char* const CartNames[] = {"Children's books", "Fiction", "Movies", "Magazines"};
const Sorted CartThings[] = {{"a picture book about ducks", 0}, {"an alphabet book", 0}, {"a pop-up book", 0}, {"a bedtime story book", 0}, {"a mystery novel", 1}, {"a western novel", 1}, {"a love story", 1}, {"a ghost novel", 1},
	{"a comedy on disc", 2}, {"a war film on disc", 2}, {"a nature film on disc", 2}, {"a concert on disc", 2}, {"a fishing monthly", 3}, {"a cooking monthly", 3}, {"a hot rod monthly", 3}, {"a knitting quarterly", 3}};
const char* const BinNames[] = {"Shredder", "Recycling", "Trash", "Lost and found"};
const Sorted BinThings[] = {{"old copies of a case file", 0}, {"a page of names and phone numbers", 0}, {"a printed witness list", 0}, {"a torn-up court form", 0}, {"soda cans", 1}, {"a newspaper", 1}, {"a cardboard box", 1}, {"an empty water bottle", 1},
	{"a banana peel", 2}, {"used tissues", 2}, {"coffee grounds", 2}, {"a dried-out pen", 2}, {"one glove", 3}, {"car keys", 3}, {"reading glasses", 3}, {"a phone charger", 3}};
const char* const PotatoNames[] = {"Seed bin", "Table bin", "Cull pile", "Back to the washer"};
const Sorted PotatoThings[] = {{"egg-sized, firm and clean", 0}, {"small, with two good eyes", 0}, {"small and firm, no marks", 0}, {"a clean one the size of an egg", 0}, {"big, smooth and firm", 1}, {"large, with shallow eyes", 1}, {"heavy and well shaped", 1}, {"big and clean, no bruises", 1},
	{"soft and wet", 2}, {"green all over", 2}, {"cut open by the digger", 2}, {"rotten at one end", 2}, {"caked with mud", 3}, {"stuck in a ball of clay", 3}, {"covered in dirt clods", 3}, {"too muddy to judge", 3}};
const char* const BoardNames[] = {"Clear", "Common", "Pallet wood", "Burn pile"};
const Sorted BoardThings[] = {{"straight, not one knot", 0}, {"clear on both sides", 0}, {"perfect grain, no marks", 0}, {"no knots, square edges", 0}, {"a few tight knots", 1}, {"two small knots, straight", 1}, {"one solid knot near the end", 1}, {"small knots, nice and flat", 1},
	{"a long split at one end", 2}, {"big loose knots", 2}, {"bark along one edge", 2}, {"twisted, but solid", 2}, {"rotten in the middle", 3}, {"broken in two", 3}, {"full of bug holes", 3}, {"soft and crumbling", 3}};

const Quiz Charts[] = {
	{"Which call light first?", "Room 4 can't catch their breath", {"Room 2 wants another pillow", "Room 7 asks about dinner", "Room 9 wants the TV on"}},
	{"Which call light first?", "Room 1 fell getting out of bed", {"Room 3 wants ice water", "Room 8 lost a slipper", "Room 5 wants the blinds shut"}},
	{"Which call light first?", "Room 6 has crushing chest pain", {"Room 1 wants a newspaper", "Room 4 is a little chilly", "Room 2 can't find the remote"}},
	{"Which call light first?", "Room 3 is bleeding through a bandage", {"Room 6 wants the door open", "Room 9 spilled some juice", "Room 5 wants to chat"}},
	{"Which call light first?", "Room 9 won't wake up", {"Room 4 wants a different channel", "Room 1 needs a pen", "Room 7 wants more coffee"}},
	{"Which call light first?", "Room 2's oxygen alarm is going", {"Room 8 wants a blanket", "Room 3 asks what day it is", "Room 6 doesn't like the soup"}}};

// The library sorts by number: 300 society, 400 language, 500 science, 600 technology, 700 arts and sport, 800 literature, 900 history.
const char* const DeweyNames[] = {"300s, society", "400s, language", "500s, science", "600s, how to do things", "700s, arts and sport", "800s, poems and plays", "900s, history and travel"};
const Sorted Readers[] = {{"beekeeping", 3}, {"the stars and planets", 2}, {"drawing faces", 4}, {"World War II", 6}, {"learning Spanish", 1}, {"poems", 5}, {"how the courts work", 0}, {"football", 4}, {"fixing engines", 3}, {"dinosaurs", 2}, {"a trip to Alaska", 6}, {"cooking venison", 3}};

const Quiz Calls[] = {
	{"Four calls at once. Which first?", "A crash with somebody trapped", {"A barking dog", "A car parked on a lawn", "A question about a permit"}},
	{"Four calls at once. Which first?", "A child missing since noon", {"A bike stolen last week", "A bent stop sign", "A rude cashier"}},
	{"Four calls at once. Which first?", "Screaming and breaking glass next door", {"Fireworks an hour ago", "A wallet somebody found", "A branch in the road"}},
	{"Four calls at once. Which first?", "A driver swerving across the highway", {"A car by a hydrant", "Paint on a shed", "A shoplifter who already left"}},
	{"Four calls at once. Which first?", "A man with a knife outside a school", {"Loud music", "A blocked driveway", "A cat in a tree"}},
	{"Four calls at once. Which first?", "An older woman who isn't answering her door", {"A noisy truck", "A missing garden gnome", "A dog off its leash"}}};
const Quiz Statements[] = {
	{"The break-in was at 2 AM. What can't be true?", "\"I saw them against the sunset.\"", {"\"My dog started barking.\"", "\"I heard glass break.\"", "\"I was asleep upstairs.\""}},
	{"The power was out all evening. What can't be true?", "\"I was watching TV when it happened.\"", {"\"I had candles lit.\"", "\"I went to bed early.\"", "\"I heard a car door.\""}},
	{"The store closed at 9. What can't be true?", "\"I was in the checkout line at 11.\"", {"\"I drove past at 10.\"", "\"The lights were off at 10.\"", "\"There was a truck out back.\""}},
	{"The car has four flat tires. What can't be true?", "\"They drove off in it doing sixty.\"", {"\"It was parked there all day.\"", "\"I heard hissing.\"", "\"Somebody ran past me.\""}},
	{"The witness lives alone. What can't be true?", "\"My roommate let them in.\"", {"\"I locked the door.\"", "\"Nobody else has a key.\"", "\"I was in the shower.\""}},
	{"It happened on the coldest night of January. What can't be true?", "\"The lake was full of swimmers.\"", {"\"My car wouldn't start.\"", "\"There were tracks in the snow.\"", "\"I had the heat on.\""}}};
const Quiz PoliceRules[] = {
	{"When do you have to read somebody their rights?", "Before questioning them in custody", {"Before any conversation", "Only after they confess", "Only for felonies"}},
	{"What do you usually need to search a house?", "A warrant, or the owner's consent", {"A hunch", "A neighbor's say-so", "Nothing at all"}},
	{"What does an arrest need?", "Probable cause", {"A signed confession", "Two witnesses", "A judge at the scene"}},
	{"Who decides whether to charge somebody?", "The district attorney", {"The arresting officer", "The victim", "The jail"}},
	{"What belongs in a report?", "What you saw, heard and did", {"Who you think is guilty", "What the neighbors suspect", "How you felt about it"}},
	{"How do you handle evidence?", "Bag it, label it, log who had it", {"Keep it in your car", "Let the victim hold it", "Clean it first"}},
	{"Somebody asks for a lawyer. What do you do?", "Stop the questions", {"Ask faster", "Tell them it's too late", "Let them go"}},
	{"How much force can you use?", "What's reasonable for the threat", {"As much as you like", "None, ever", "Whatever they used, plus one"}}};
const Quiz Medicine[] = {
	{"Who do you treat first?", "The one who's unconscious and gasping", {"The one with a sprained wrist", "The one with a bloody nose", "The one who's walking around"}},
	{"Crushing chest pain that runs down the left arm.", "A heart attack", {"A cold", "Hay fever", "A sprain"}},
	{"One side of the face droops and the speech is slurred.", "A stroke", {"A toothache", "Food poisoning", "A sunburn"}},
	{"Blood is pumping from a leg. What comes first?", "Firm, direct pressure", {"A glass of water", "A splint", "Taking their temperature"}},
	{"Swollen lips and trouble breathing after a bee sting.", "A severe allergic reaction", {"A normal sting", "A cold", "Heartburn"}},
	{"Pale, confused and pulled out of an icy lake.", "Hypothermia", {"A fever", "Heat stroke", "An allergy"}},
	{"A burned hand, just now. What helps?", "Cool running water", {"Butter", "Ice straight on the skin", "Rubbing it dry"}},
	{"No pulse and not breathing. What do you do?", "Start chest compressions", {"Wait for the doctor", "Give them water", "Sit them up"}}};
const Quiz FireRules[] = {
	{"A grease fire on a stove. What puts it out?", "A lid, and the heat off", {"Water", "Flour", "Fanning it"}},
	{"The door is hot. What do you do?", "Leave it shut and go another way", {"Open it fast", "Lean on it", "Wait beside it"}},
	{"Where is the best air in a smoky room?", "Near the floor", {"Near the ceiling", "By the light", "In the closet"}},
	{"What does a fire need to burn?", "Heat, fuel and oxygen", {"Heat, water and light", "Fuel and darkness", "Only fuel"}},
	{"Who goes into a burning building?", "Two together, with two ready outside", {"One person, fast", "Everybody at once", "Whoever is closest, alone"}},
	{"The electrical panel is burning. What comes first?", "Cutting the power", {"A garden hose", "A wet towel", "Pulling it off the wall"}},
	{"What do you check on the air tank before going in?", "That it's full and the mask seals", {"That it's shiny", "The color", "Nothing, there's no time"}},
	{"The floor feels soft under your boots. What do you do?", "Back out the way you came", {"Jump to test it", "Walk to the middle", "Keep going"}}};
const Quiz LawRules[] = {
	{"Your client took $900 without force. What is that?", "Theft, a misdemeanor", {"Robbery, a felony", "Burglary, a felony", "No crime at all"}},
	{"Who has to prove the case?", "The state, beyond a reasonable doubt", {"Your client", "The judge", "The jury"}},
	{"How many jurors have to agree to convict?", "All twelve", {"Seven", "Nine", "Eleven"}},
	{"The witness only heard it from a friend. What is that?", "Hearsay", {"Proof", "Perjury", "A confession"}},
	{"What has to be shown at a preliminary hearing?", "Probable cause of a felony", {"Guilt beyond a doubt", "A motive", "A signed plea"}},
	{"What turns theft into robbery?", "Force, or the threat of it", {"Doing it at night", "Taking cash", "Having a partner"}},
	{"Your client skips court while out on bail. What can that add?", "A charge of bail jumping", {"Nothing", "A parking ticket", "A lighter sentence"}},
	{"Who decides the sentence?", "The judge", {"The jury", "The district attorney", "The sheriff"}}};
const Quiz Crossing[] = {
	{"The witness says it was too dark to see. What do you ask?", "Then how did you see their face?", {"Where do you work?", "Do you mind the dark?", "What's your dog's name?"}},
	{"The witness wasn't wearing their glasses. What do you ask?", "How well do you see without them?", {"What color are they?", "Where did you buy them?", "Do you like to read?"}},
	{"The witness had been at a bar all night. What do you ask?", "How much did you have to drink?", {"Was the music good?", "Who won at pool?", "Do you tip well?"}},
	{"The witness made a deal with the D.A. What do you ask?", "What were you promised for this?", {"How is your family?", "Do you like the D.A.?", "Are you comfortable?"}},
	{"The witness was two blocks away. What do you ask?", "How far away were you standing?", {"Do you walk a lot?", "Which street is nicer?", "Was it cold?"}},
	{"The witness changed their story. What do you ask?", "Is that what you told the police?", {"Do you like stories?", "Can you speak up?", "How old are you?"}}};
const Quiz Woods[] = {
	{"Which way does a leaning tree want to fall?", "The way it leans", {"Uphill", "Toward the stump", "It doesn't matter"}},
	{"How far away should everybody else be?", "Two tree lengths", {"Ten feet", "One big step", "Right behind you"}},
	{"Which tree is the most dangerous to cut?", "One with dead limbs hanging in it", {"A short straight one", "One standing by itself", "One with green leaves"}},
	{"What do you clear before you cut?", "A path to get away", {"The bark", "A place to sit", "The next stump"}},
	{"What do you cut first?", "A notch on the side it should fall", {"All the way through", "The back, halfway", "The top"}},
	{"Which ones does the forester want cut?", "The ones with paint on the trunk", {"The tallest ones", "The ones by the road", "All of them"}}};
const Quiz FarmRules[] = {
	{"How often are most dairy cows milked?", "Two or three times a day", {"Once a week", "Every other day", "Every hour"}},
	{"When do potatoes go in the ground around here?", "Late April and May", {"July", "October", "January"}},
	{"When do most of them get dug?", "September and October", {"May and June", "December", "February"}},
	{"What turns a potato green?", "Light", {"Cold water", "Too much rain", "Fertilizer"}},
	{"Why do you hill soil up around the plants?", "To keep light off the potatoes", {"To scare off birds", "To cool the leaves", "To look tidy"}},
	{"What keeps a herd healthy in winter?", "Dry bedding and clean water", {"Music", "Bigger fences", "Less feed"}},
	{"Why plant something else in the field next year?", "It breaks up pests and disease", {"The neighbors like it", "It's the law", "It saves gas"}},
	{"What is a heifer?", "A young cow that hasn't had a calf", {"An old bull", "A steer", "A newborn calf"}}};
const Quiz TradeRules[] = {
	{"How far apart are wall studs usually set?", "16 inches, center to center", {"6 inches", "3 feet", "5 feet"}},
	{"What do you do before touching a wire?", "Turn the power off and test it", {"Wet your hands", "Pull it", "Paint it"}},
	{"How deep do footings go this far north?", "Below the frost, about 4 feet", {"6 inches", "1 foot", "On top of the grass"}},
	{"What does a vapor barrier keep out of the walls?", "Moisture", {"Noise", "Light", "Mice"}},
	{"What goes on the roof under the shingles?", "Underlayment", {"Carpet", "Drywall", "Paint"}},
	{"What do you do before you dig?", "Call to have buried lines marked", {"Water the lawn", "Nothing", "Call after you hit something"}},
	{"What does the bubble in a level tell you?", "If it's straight across or straight up", {"How heavy it is", "The temperature", "How long it is"}},
	{"Which goes in first?", "Wires and pipes, then drywall", {"Paint, then wires", "Carpet, then pipes", "Drywall, then studs"}}};

// The unrest

const Quiz Ledgers[] = {
	{"Four bills for the same month of the war. Which one is wrong?", "Shells, paid for twice, never delivered", {"Boots, 4,000 pairs", "Fuel for the trucks", "Blankets and tents"}},
	{"Who got the money?", "A company set up the week before the vote", {"The army's own paymaster", "The state treasurer", "The post office"}},
	{"The list of the dead went out late. What does the stamp say?", "HOLD UNTIL AFTER THE VOTE", {"PRINTED TWICE BY MISTAKE", "RETURNED, NO POSTAGE", "FILED ON TIME"}},
	{"Which paper would hold up in court?", "The signed original", {"A photo of a photo", "Somebody's notes about it", "A page with no date"}},
	{"What do you write down first?", "The box and the page number", {"What you think it means", "The color of the folder", "Who you'll tell"}},
	{"Two pages give two different dates. Which do you trust?", "The one with the bank's stamp", {"The one that suits you", "The newer paper", "Neither, so you throw both out"}}};
const char* const Appeals[] = {"Talk about what it costs them", "Ask about their family", "Let them finish, then answer", "Give them something small to do"};
const Sorted Doubts[] = {{"\"I can't afford to get involved.\"", 0}, {"\"My hours got cut and I've got bills.\"", 0}, {"\"What's it to me? I just want to get paid.\"", 0}, {"\"My sister's boy is over there.\"", 1}, {"\"I've got people to think of.\"", 1}, {"\"My dad served. I don't know what he'd say.\"", 1},
	{"\"Everybody shouts at me about this. Nobody listens.\"", 2}, {"\"You don't even know what I think.\"", 2}, {"\"Let me tell you something first.\"", 2}, {"\"I'd like to help, but I'm no fighter.\"", 3}, {"\"What could somebody like me do?\"", 3}, {"\"I'm too old for any of this.\"", 3}};
const Quiz Papers[] = {
	{"Four cars at the checkpoint. Which one do you pull over?", "The one that turned around when it saw you", {"A nurse going on shift", "The milk truck, right on time", "An older couple with groceries"}},
	{"Which pass is no good?", "One that ran out yesterday", {"One that's creased", "One signed this morning", "One with coffee on it"}},
	{"The driver says the truck is empty. What gives it away?", "It's riding low on its springs", {"The driver yawns", "The radio is on", "It has a cracked mirror"}},
	{"No pass, and somebody bleeding in the back seat. What do you do?", "Wave them through to the hospital", {"Make them wait", "Search the trunk first", "Send them home"}},
	{"What do you look at first?", "The name and the date", {"The color of the car", "Their shoes", "The weather"}},
	{"Somebody you know wants through without a pass. What do you do?", "Ask where they're going and write it down", {"Pretend you never met", "Take their keys", "Charge them $20"}}};
const Quiz PeaceTerms[] = {
	{"The captain wants every barricade down first. What do you offer?", "Both sides step back at the same hour", {"Nothing, and you walk out", "All of them, right now", "A fight for them"}},
	{"The committee wants the tax gone. What could they live with?", "A town vote on it, in writing", {"A speech", "A handshake", "A statue"}},
	{"What about the people the troops took?", "They come home before anybody signs", {"They can stay where they are", "We'll talk about it next year", "What people?"}},
	{"Somebody shouts a name across the table. What do you do?", "Call ten minutes and start again", {"Shout back", "Write the name down", "Turn off the lights"}},
	{"What do you never promise?", "Something you can't deliver", {"Fresh coffee", "To come back tomorrow", "To write it all down"}},
	{"Where do you hold the talks?", "Somewhere neither side holds", {"In the captain's tent", "On top of the barricade", "Over the radio"}}};

// The other kind of work: read them and answer it.
const char* const Answers[] = {"Put your hand on the phone", "Step back and let them breathe", "Drop your voice and wait", "Hold their eye and say the number again"};
const Sorted TellSigns[] = {{"Their eyes go to the phone.", 0}, {"One hand slides toward the phone.", 0}, {"They say they need to make a call.", 0}, {"They're shaking too hard to think.", 1}, {"They can't get a word out.", 1}, {"They look like they might faint.", 1},
	{"They start shouting so the street can hear.", 2}, {"They get loud and wave their arms.", 2}, {"They yell that everybody will know.", 2}, {"They laugh it off.", 3}, {"They say you're bluffing.", 3}, {"They shrug and turn away.", 3}};

std::string Dollars2(int Cents)
{
	const int Rest = Cents % 100;
	return "$" + std::to_string(Cents / 100) + (Rest < 10 ? ".0" : ".") + std::to_string(Rest);
}
std::string ShelfNumber(int Tenths)
{
	const std::string Whole = std::to_string(Tenths / 10);
	return std::string(Whole.size() < 3 ? 3 - Whole.size() : 0, '0') + Whole + "." + std::to_string(Tenths % 10); // libraries write 057.5
}

// The question for this round. A game never asks the same one twice until it has asked them all.
template <size_t Count> void AskQuiz(GameBoard& Out, const MiniGame& Game, const Quiz (&Bank)[Count])
{
	const Quiz& Next = Bank[static_cast<size_t>(Luck::Mixed(Luck::Whole(Game), 40, static_cast<int>(Count))[static_cast<size_t>(Game.Round) % Count])];
	Out.Prompt = Next.Ask;
	for (int Card : Luck::Mixed(Game, 60, 4))
	{
		if (Card == 3) { Out.Answer = static_cast<int>(Out.Options.size()); }
		Out.Options.push_back(Card == 3 ? Next.Right : Next.Wrong[Card]);
	}
}
template <size_t Count, size_t Places> void AskSort(GameBoard& Out, const MiniGame& Game, const Sorted (&Bank)[Count], const char* const (&Names)[Places], const std::string& Before, const char* After)
{
	const Sorted& Next = Bank[static_cast<size_t>(Luck::Mixed(Luck::Whole(Game), 40, static_cast<int>(Count))[static_cast<size_t>(Game.Round) % Count])];
	Out.Prompt = Before + Next.Name + After;
	for (const char* Name : Names) { Out.Options.push_back(Name); }
	Out.Answer = Next.Where;
}
// Four things to remember, then four questions about them. The fifth value belongs to none.
void AskRecall(GameBoard& Out, const MiniGame& Game, const std::vector<std::string>& Names, const std::vector<std::string>& Values, const std::string& Before, const char* After)
{
	const MiniGame All = Luck::Whole(Game);
	const std::vector<int> Given = Luck::Mixed(All, 70, static_cast<int>(Values.size())), Asked = Luck::Mixed(All, 80, 4);
	for (size_t Index = 0; Index < 4; ++Index) { Out.Memo += (Index ? "\n" : "") + Names[Index] + ": " + Values[static_cast<size_t>(Given[Index])]; }
	const size_t Now = static_cast<size_t>(Asked[static_cast<size_t>(Game.Round % 4)]);
	Out.Prompt = Before + Names[Now] + After;
	Out.Options = Values;
	Out.Answer = Given[Now];
}
void AskNumber(GameBoard& Out, const MiniGame& Game, int Right, const std::string& Ask, int Step)
{
	Out.Prompt = Ask;
	std::vector<int> Numbers = {Right, Right + Step, Right + 2 * Step, Right >= Step ? Right - Step : Right + 3 * Step};
	std::sort(Numbers.begin(), Numbers.end());
	if (Luck::Below(Game, 65, 2)) { std::reverse(Numbers.begin(), Numbers.end()); }
	for (int Number : Numbers)
	{
		if (Number == Right) { Out.Answer = static_cast<int>(Out.Options.size()); }
		Out.Options.push_back(std::to_string(Number));
	}
}
void AskChange(GameBoard& Out, const MiniGame& Game, const char* What)
{
	const int Cost = 400 + 25 * Luck::Below(Game, 100, 60), Paid = Cost < 1000 ? 1000 : 2000;
	const int Right = Paid - Cost;
	std::vector<int> Wrong = {Right + 100, Right - 25, Right + 25};
	if (Right >= 200) { Wrong[0] = Luck::Below(Game, 101, 2) ? Right - 100 : Right + 100; }
	if (Wrong[1] <= 0) { Wrong[1] = Right + 50; }
	Out.Prompt = std::string(What) + Dollars2(Cost) + ". They hand you " + Dollars2(Paid) + ". How much back?";
	for (int Card : Luck::Mixed(Game, 102, 4))
	{
		if (Card == 3) { Out.Answer = static_cast<int>(Out.Options.size()); }
		Out.Options.push_back(Dollars2(Card == 3 ? Right : Wrong[static_cast<size_t>(Card)]));
	}
}
void AskCourse(GameBoard& Out, const MiniGame& Game)
{
	switch (static_cast<Course>(Game.Subject))
	{
	case Course::FireSchool: AskQuiz(Out, Game, FireRules); break;
	case Course::Paramedic: AskQuiz(Out, Game, Medicine); break;
	case Course::LawSchool: AskQuiz(Out, Game, LawRules); break;
	case Course::FarmCourse: AskQuiz(Out, Game, FarmRules); break;
	case Course::BuildingTrades: AskQuiz(Out, Game, TradeRules); break;
	default: AskQuiz(Out, Game, PoliceRules); break;
	}
}

void Deal(GameBoard& Out, const MiniGame& Game)
{
	switch (Game.What)
	{
	case Task::StockShelves: AskSort(Out, Game, ShelfThings, ShelfNames, "Next off the cart: ", ". Which shelf?"); break;
	case Task::SortReturns: AskSort(Out, Game, CartThings, CartNames, "In the return slot: ", ". Which cart?"); break;
	case Task::EmptyBins: AskSort(Out, Game, BinThings, BinNames, "Under a desk you find ", ". Where does it go?"); break;
	case Task::GradePotatoes: AskSort(Out, Game, PotatoThings, PotatoNames, "On the belt: ", ". Where does it go?"); break;
	case Task::GradeBoards: AskSort(Out, Game, BoardThings, BoardNames, "Off the saw: ", ". Which pile?"); break;
	case Task::ShakeDown: AskSort(Out, Game, TellSigns, Answers, "", " What do you do?"); break;
	case Task::DigRecords: AskQuiz(Out, Game, Ledgers); break;
	case Task::WinOver: AskSort(Out, Game, Doubts, Appeals, "", " What do you do?"); break;
	case Task::CheckPapers: AskQuiz(Out, Game, Papers); break;
	case Task::Broker: AskQuiz(Out, Game, PeaceTerms); break;
	case Task::HelpReader:
	{
		const Sorted& Next = Readers[static_cast<size_t>(Luck::Mixed(Luck::Whole(Game), 40, 12)[static_cast<size_t>(Game.Round % 12)])];
		Out.Prompt = std::string("Somebody wants a book about ") + Next.Name + ". Which shelves?";
		for (int Index = 0; Index < 4; ++Index) { Out.Options.push_back(DeweyNames[(Next.Where + 7 - Luck::Below(Game, 61, 4) + Index) % 7]); }
		Out.Answer = static_cast<int>(std::find(Out.Options.begin(), Out.Options.end(), std::string(DeweyNames[Next.Where])) - Out.Options.begin());
		break;
	}
	case Task::ReadCharts: AskQuiz(Out, Game, Charts); break;
	case Task::AnswerCalls: AskQuiz(Out, Game, Calls); break;
	case Task::TakeStatement: AskQuiz(Out, Game, Statements); break;
	case Task::WriteReport: AskQuiz(Out, Game, PoliceRules); break;
	case Task::SizeUpScene: case Task::FirstAid: AskQuiz(Out, Game, Medicine); break;
	case Task::GearUp: AskQuiz(Out, Game, FireRules); break;
	case Task::FindLaw: AskQuiz(Out, Game, LawRules); break;
	case Task::CrossExamine: AskQuiz(Out, Game, Crossing); break;
	case Task::PickTree: AskQuiz(Out, Game, Woods); break;
	case Task::Lesson: case Task::Exam: AskCourse(Out, Game); break;
	case Task::ShelveBooks:
	{
		std::vector<int> Row;
		int Number = 200 + Luck::Below(Game, 50, 2500);
		for (unsigned Index = 0; Index < 5; ++Index) { Row.push_back(Number); Number += 3 + Luck::Below(Game, 51 + Index, 900); }
		Out.Answer = Luck::Below(Game, 60, 5);
		Out.Prompt = "Where does " + ShelfNumber(Row[static_cast<size_t>(Out.Answer)]) + " go?";
		Row.erase(Row.begin() + Out.Answer);
		Out.Options.push_back("Before " + ShelfNumber(Row[0]));
		for (size_t Index = 0; Index + 1 < Row.size(); ++Index) { Out.Options.push_back(ShelfNumber(Row[Index]) + " to " + ShelfNumber(Row[Index + 1])); }
		Out.Options.push_back("After " + ShelfNumber(Row.back()));
		break;
	}
	case Task::DeliverTrays: case Task::HandShoes:
	{
		const bool bTrays = Game.What == Task::DeliverTrays;
		const MiniGame All = Luck::Whole(Game);
		std::vector<std::string> Names;
		int Room = bTrays ? 101 + Luck::Below(All, 90, 6) : 1;
		for (unsigned Index = 0; Index < 4; ++Index) { Names.push_back((bTrays ? "Room " : "Lane ") + std::to_string(Room)); Room += 1 + Luck::Below(All, 91 + Index, bTrays ? 5 : 3); }
		if (bTrays) { AskRecall(Out, Game, Names, {"No salt", "Soft food", "No sugar", "Regular", "No dairy"}, "Which tray goes to ", "?"); }
		else { AskRecall(Out, Game, Names, {"Size 6", "Size 7", "Size 9", "Size 10", "Size 12"}, "Which shoes go to ", "?"); }
		break;
	}
	case Task::LockUp: AskRecall(Out, Game, {"Records room", "Front doors", "Jury room", "Boiler room"}, {"Red key", "Blue key", "Brass key", "Square key", "Key with tape on it"}, "Which key? ", "."); break;
	case Task::HandOver: AskRecall(Out, Game, {"Name", "Allergy", "Took today", "Hurts"}, {"Left side", "Aspirin", "Peanuts", "Pat", "Right knee"}, "The nurse asks. ", "?"); break;
	case Task::CheckDelivery:
	{
		static const char* const Goods[] = {"cans of soup", "bags of chips", "bottles of juice", "boxes of cereal"};
		const int Crate = 6 + 2 * Luck::Below(Game, 51, 4), Crates = 2 + Luck::Below(Game, 52, 3), Loose = Luck::Below(Game, 53, 5), Short = 1 + Luck::Below(Game, 54, 6);
		AskNumber(Out, Game, Short, "The slip says " + std::to_string(Crate * Crates + Loose + Short) + " " + Goods[Luck::Below(Game, 50, 4)] + ". You count " + std::to_string(Crates) + " crates of " + std::to_string(Crate)
			+ (Loose ? " and " + std::to_string(Loose) + " loose" : std::string()) + ". How many are missing?", 1);
		break;
	}
	case Task::CountHerd:
	{
		const int Gate = 8 + Luck::Below(Game, 51, 14), Trough = 6 + Luck::Below(Game, 52, 16), Out2 = 1 + Luck::Below(Game, 53, 7);
		AskNumber(Out, Game, Out2, "There should be " + std::to_string(Gate + Trough + Out2) + " head. You count " + std::to_string(Gate) + " by the gate and " + std::to_string(Trough) + " at the trough. How many got out?", 1);
		break;
	}
	case Task::MixFeed:
	{
		const int Cows = 5 + Luck::Below(Game, 51, 8), Each = 40 + 5 * Luck::Below(Game, 52, 5), Left = 20 + 10 * Luck::Below(Game, 53, 9);
		AskNumber(Out, Game, Left, "Each cow gets " + std::to_string(Each) + " pounds. " + std::to_string(Cows) + " cows are waiting and " + std::to_string(Cows * Each - Left) + " pounds are in the mixer. How many more?", 10);
		break;
	}
	case Task::ScaleLogs:
	{
		const int Logs = 5 + Luck::Below(Game, 51, 8), Each = 6 + Luck::Below(Game, 52, 5), Left = 4 + 2 * Luck::Below(Game, 53, 9);
		AskNumber(Out, Game, Left, "The order is " + std::to_string(Logs * Each + Left) + " boards. " + std::to_string(Logs) + " logs make " + std::to_string(Each) + " each. How many boards short?", 2);
		break;
	}
	case Task::RingUp: AskChange(Out, Game, "The groceries come to "); break;
	default: AskChange(Out, Game, "Shoes and a lane come to "); break;
	}
}
}

// In the order of Task.
const TaskFacts& FactsOf(Task What)
{
	static const TaskFacts List[] = {
		{"Pick the lock", GameKind::Lock, TaskSort::Crime, 1, "Find the spot where the pin gives.", "The further the lock turns, the closer you are."},
		{"Crack the safe", GameKind::Safe, TaskSort::Crime, 3, "Turn the dial slowly and feel for the click.", "Set each number where the click is strongest."},
		{"Shut off the alarm", GameKind::Wires, TaskSort::Crime, 2, "Which wire runs to the siren?", "Follow it with your eyes before you cut."},
		{"Pick their pocket", GameKind::Swing, TaskSort::Crime, 2, "Reach in while they're looking away.", "Move only while the mark is in the green."},
		{"Bag it up", GameKind::Fill, TaskSort::Home, 5, "Stop when the scale reads right.", "Light bags cost you customers. Heavy bags cost you money."},
		{"Lean on them", GameKind::Cards, TaskSort::Crime, 3, "", "Watch what they do. Scare them too much and they call the police. Too little and they don't pay."},
		{"Follow them", GameKind::Swing, TaskSort::Crime, 3, "Move when they aren't looking back.", "Too close and they notice. Too far and you lose them."},
		{"Finish the job", GameKind::Swing, TaskSort::Crime, 2, "Wait until the street is empty.", "Move only while the mark is in the green."},
		{"Check the delivery", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Stock the shelves", GameKind::Cards, TaskSort::Work, 6, "", ""},
		{"Ring up customers", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Sort the returns", GameKind::Cards, TaskSort::Work, 5, "", ""},
		{"Shelve the books", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Help a reader", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Empty the bins", GameKind::Cards, TaskSort::Work, 5, "", ""},
		{"Mop the hall", GameKind::Floor, TaskSort::Work, 1, "Clean every spot before the bucket runs dry.", ""},
		{"Lock up", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Answer the call lights", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Deliver the trays", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Move a patient", GameKind::Swing, TaskSort::Work, 3, "Lift together, when the bed is steady.", "Go while the mark is in the green."},
		{"Set the furnace", GameKind::Lock, TaskSort::Work, 2, "Find the setting where the metal runs right.", "The further the needle swings, the closer you are."},
		{"Pour the castings", GameKind::Fill, TaskSort::Work, 3, "Stop the pour inside the line.", "Too little leaves a gap. Too much spills."},
		{"Grind the edges", GameKind::Floor, TaskSort::Work, 1, "Grind off every rough spot before the wheel wears out.", ""},
		{"Hand out shoes", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Work the counter", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Fix the pin machine", GameKind::Wires, TaskSort::Work, 2, "Which cable runs to the stuck arm?", "Follow it with your eyes."},
		{"Answer the calls", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Take a statement", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Write the report", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Size up the scene", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Chest compressions", GameKind::Swing, TaskSort::Work, 5, "Push on the beat.", "Go while the mark is in the green."},
		{"Hand over the patient", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Gear up", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Hold the hose", GameKind::Swing, TaskSort::Work, 4, "Open it when you're on the base of the fire.", "Go while the mark is in the green."},
		{"Search the rooms", GameKind::Floor, TaskSort::Work, 1, "Check every marked room before your air runs out.", ""},
		{"Look up the law", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Question the witness", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Close to the jury", GameKind::Swing, TaskSort::Work, 3, "Make your point while they're listening.", "Speak while the mark is in the green."},
		{"Milk the cows", GameKind::Fill, TaskSort::Work, 4, "Take the milker off when she's done.", "Too soon leaves milk behind. Too late makes her sore."},
		{"Mix the feed", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Clean the barn", GameKind::Floor, TaskSort::Work, 1, "Clear every dirty spot before they come back in.", ""},
		{"Count the herd", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Mend the fence", GameKind::Wires, TaskSort::Work, 2, "Which wire runs to the broken post?", "Follow it with your eyes."},
		{"Load the trailer", GameKind::Swing, TaskSort::Work, 4, "Swing the gate when the next steer walks up.", "Go while the mark is in the green."},
		{"Plant the rows", GameKind::Swing, TaskSort::Work, 5, "Drop the seed on the mark.", "Go while the mark is in the green."},
		{"Grade the potatoes", GameKind::Cards, TaskSort::Work, 6, "", ""},
		{"Fill the truck", GameKind::Fill, TaskSort::Work, 3, "Stop the belt when the box is full.", "Too little wastes a trip. Too much spills on the road."},
		{"Scale the logs", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Set the saw", GameKind::Lock, TaskSort::Work, 3, "Find the setting where the blade runs true.", "The further the needle swings, the closer you are."},
		{"Grade the boards", GameKind::Cards, TaskSort::Work, 6, "", ""},
		{"Read the woods", GameKind::Cards, TaskSort::Work, 3, "", ""},
		{"Cut the tree", GameKind::Swing, TaskSort::Work, 5, "Swing when the axe lines up with the notch.", "Go while the mark is in the green."},
		{"Load the logs", GameKind::Fill, TaskSort::Work, 3, "Let go when the log is over the bunk.", "Too low knocks the truck. Too high drops it."},
		{"Cook a meal", GameKind::Fill, TaskSort::Home, 2, "Take it off the heat when it's done.", "Too soon is raw. Too late is burned."},
		{"Work out", GameKind::Swing, TaskSort::Home, 4, "Push at the bottom of the breath.", "Go while the mark is in the green."},
		{"Fix something up", GameKind::Wires, TaskSort::Home, 2, "Which wire runs to the dead part?", "Follow it with your eyes."},
		{"Rewire a room", GameKind::Wires, TaskSort::Home, 3, "Which wire runs to the dead outlet?", "Follow it with your eyes."},
		{"Fix the pipes", GameKind::Fill, TaskSort::Home, 3, "Tighten it until the drip stops.", "Too loose leaks. Too tight cracks."},
		{"Hang the cabinets", GameKind::Lock, TaskSort::Home, 3, "Find where it sits level.", "The further the needle swings, the closer you are."},
		{"Lay the floor", GameKind::Swing, TaskSort::Home, 5, "Drive the nail when the board is tight.", "Go while the mark is in the green."},
		{"Paint the walls", GameKind::Floor, TaskSort::Home, 1, "Cover every bare patch before the roller runs dry.", ""},
		{"Dig the footing", GameKind::Floor, TaskSort::Home, 1, "Dig out every marked square before dark.", ""},
		{"Pour the slab", GameKind::Fill, TaskSort::Home, 4, "Stop the truck when the form is full.", "Too little leaves a gap. Too much spills."},
		{"Raise the frame", GameKind::Swing, TaskSort::Home, 5, "Nail it when the wall stands straight.", "Go while the mark is in the green."},
		{"Shingle the roof", GameKind::Floor, TaskSort::Home, 1, "Cover every open patch before the rain comes.", ""},
		{"Class", GameKind::Cards, TaskSort::School, 4, "", "The exam asks the same kind of questions."},
		{"Exam", GameKind::Cards, TaskSort::School, 5, "", "You need three out of five."},
		{"Stitch it up", GameKind::Swing, TaskSort::Home, 5, "Push the needle through between breaths.", "Go while the mark is in the green. Neat stitches leave less of a scar."},
		{"Set the bone", GameKind::Lock, TaskSort::Home, 2, "Pull, and feel for where the ends meet.", "The more it gives, the straighter it is. Crooked bones heal crooked."},
		{"Get the bullet out", GameKind::Safe, TaskSort::Home, 2, "Go in slowly and feel for metal.", "Close the tweezers where you feel it click."},
		{"First aid", GameKind::Cards, TaskSort::Home, 3, "", "A paramedic would know this."},
		{"Search the records", GameKind::Cards, TaskSort::Home, 4, "", ""},
		{"Talk them round", GameKind::Cards, TaskSort::Home, 3, "", "Listen to what's really bothering them."},
		{"Fill the sandbags", GameKind::Fill, TaskSort::Home, 3, "Stop when the bag is full.", "Half a bag stops nothing. Too full and nobody can lift it."},
		{"Hold the line", GameKind::Swing, TaskSort::Home, 5, "Stay down, and move when it goes quiet.", "Go while the mark is in the green. Every slip can get you hurt."},
		{"Check papers", GameKind::Cards, TaskSort::Work, 4, "", ""},
		{"Cut the power", GameKind::Wires, TaskSort::Crime, 2, "Which cable runs to their floodlights?", "Follow it with your eyes before you cut."},
		{"Make peace", GameKind::Cards, TaskSort::Home, 4, "", "Three out of four, or nobody signs."}};
	static_assert(sizeof(List) / sizeof(List[0]) == static_cast<size_t>(Task::Count), "one row for every task");
	return List[static_cast<int>(What)];
}

GameBoard BoardOf(const MiniGame& Game)
{
	const TaskFacts& Facts = FactsOf(Game.What);
	GameBoard Out;
	Out.Style = StyleOf(Game.What);
	Out.Title = Facts.Title;
	Out.Prompt = Facts.Prompt;
	Out.Help = Facts.Help;
	if (Out.Style == GameStyle::Meter)
	{
		Out.Low = MeterLow(Game);
		Out.High = MeterHigh(Game);
		if (Game.What == Task::LiftWallet && Game.Round > 0) { Out.Prompt = "Now lift it out."; }
		if (Game.What == Task::Strike && Game.Round > 0) { Out.Prompt = "Now, before they turn around."; }
	}
	if (Facts.Kind == GameKind::Cards) { Deal(Out, Game); }
	if (Facts.Kind == GameKind::Wires)
	{
		const int Count = 4 + (Game.Skill < 4 ? 1 : 0);
		Out.EndName = Game.What == Task::CutAlarm ? "Siren" : Game.What == Task::FixPins ? "Stuck arm" : Game.What == Task::MendFence ? "Broken post" : Game.What == Task::WireRoom ? "Dead outlet" : Game.What == Task::CutPower ? "Floodlights" : "Dead part";
		Out.Ends = Luck::Mixed(Game, 20, Count);
		Out.Goal = Luck::Below(Game, 30, Count);
		for (int Index = 0; Index < Count; ++Index) { Out.Options.push_back(std::to_string(Index + 1)); if (Out.Ends[static_cast<size_t>(Index)] == Out.Goal) { Out.Answer = Index; } }
	}
	return Out;
}
}
