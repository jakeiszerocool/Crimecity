#include "TownMind.h"
#include <algorithm>
#include <cctype>

namespace Town
{
namespace
{
constexpr float OpenUpTrust = 15.f; // the same trust that gets you an old story from the menu
constexpr size_t MaxTold = 10;

// Reading what the player typed

// Lower case, no punctuation, one space around every word, so " word " finds whole words only.
std::string PlainWords(const std::string& Line)
{
	std::string Out = " ";
	for (char Letter : Line)
	{
		const unsigned char Code = static_cast<unsigned char>(Letter);
		if (Letter == '\'') { continue; }
		if (Code == 0xE2 || Code == 0x80 || Code == 0x99) { continue; } // a curly apostrophe
		const char Next = (std::isalnum(Code) || Code > 127) ? static_cast<char>(std::tolower(Code)) : ' ';
		if (Next != ' ' || Out.back() != ' ') { Out += Next; }
	}
	if (Out.back() != ' ') { Out += ' '; }
	return Out;
}

bool SaysAny(const std::string& Plain, std::initializer_list<const char*> Phrases)
{
	return std::any_of(Phrases.begin(), Phrases.end(), [&Plain](const char* Phrase) { return Plain.find(std::string(" ") + Phrase + " ") != std::string::npos; });
}
bool StartsAny(const std::string& Plain, std::initializer_list<const char*> Phrases)
{
	return std::any_of(Phrases.begin(), Phrases.end(), [&Plain](const char* Phrase) { return Plain.rfind(std::string(" ") + Phrase + " ", 0) == 0; });
}
int CountWords(const std::string& Plain) { return static_cast<int>(std::count(Plain.begin(), Plain.end(), ' ')) - 1; }

std::string LowerText(std::string Text)
{
	for (char& Letter : Text) { Letter = static_cast<char>(std::tolower(static_cast<unsigned char>(Letter))); }
	return Text;
}

// The deed a sentence is about, or Count.
Deed DeedIn(const std::string& Plain)
{
	if (SaysAny(Plain, {"kill", "killed", "murder", "murdered", "murderer", "killer", "killing", "dead", "died"})) { return Deed::Kill; }
	if (SaysAny(Plain, {"kidnap", "kidnapped", "kidnapping", "took hostage"})) { return Deed::Kidnap; }
	if (SaysAny(Plain, {"hurt", "beat up", "attacked", "attack", "hit", "punched", "jumped"})) { return Deed::Hurt; }
	if (SaysAny(Plain, {"rob", "robbed", "robbery", "robbing", "robber", "stole", "steal", "stealing", "stolen", "held up"})) { return Deed::Robbery; }
	if (SaysAny(Plain, {"burglar", "burglary", "broke into", "break in", "broke in", "burglarized"})) { return Deed::Burglary; }
	if (SaysAny(Plain, {"extort", "extorted", "extorting", "extortion", "shaking down", "shakedown", "protection money"})) { return Deed::Extortion; }
	if (SaysAny(Plain, {"dealing", "sells drugs", "selling drugs", "deals drugs"})) { return Deed::Dealing; }
	if (SaysAny(Plain, {"threatened", "threat"})) { return Deed::Threat; }
	return Deed::Count;
}

std::string WithArticle(const std::string& Title) { return (std::string("aeiou").find(Title[0]) != std::string::npos ? "an " : "a ") + Title; }

std::string FirstOf(const std::string& Name)
{
	if (HasTitle(Name)) { return Name; }
	return Name.substr(0, Name.find(' '));
}

// Whether this NPC would know them at all: family, friends, people in their own story, or anyone they have a feeling or a memory about.
bool KnowsOf(const Npc& Me, const Npc& Other)
{
	if (Me.Ties.count(Other.Id) || Me.Opinions.count(Other.Id) || Me.CrewOf == Other.Id || Me.Where == Place::Jail || Me.Where == Place::Prison) { return Me.Where == Other.Where || Me.Ties.count(Other.Id) || Me.Opinions.count(Other.Id); }
	if (!OwnWords(Me.Name, Topic::Person, Other.Name).empty()) { return true; }
	if (Me.House >= 0 && Me.House == Other.House) { return true; }
	if (IsLaw(Other)) { return true; }
	const auto IsRegular = [](const Npc& Person) { return (Person.House < 0 || !Person.Lines.empty()) && Person.Job != Role::Inmate && Person.Job != Role::Guard && Person.Job != Role::Soldier; };
	if (IsRegular(Me) && IsRegular(Other)) { return true; } // everyone downtown knows everyone downtown
	return std::any_of(Me.Memories.begin(), Me.Memories.end(), [&Other](const Memory& Known) { return Known.Actor == Other.Id || Known.Target == Other.Id; });
}

// Somebody named in the line, by first name, last name or "your sister". People this NPC knows win over strangers with the same name.
PersonId PersonIn(const Sim& World, const Npc& Me, const std::string& Plain)
{
	for (const auto& Tie : Me.Ties) { if (SaysAny(Plain, {("your " + Tie.second).c_str()})) { return Tie.first; } }
	PersonId Best = Nobody;
	int BestScore = 0;
	for (const Npc& Other : World.Npcs())
	{
		if (Other.Id == Me.Id) { continue; }
		const std::string Name = PlainWords(Other.Name);
		int Score = 0;
		if (Plain.find(Name) != std::string::npos) { Score = 8; }
		else
		{
			const std::string First = PlainWords(FirstOf(Other.Name));
			const size_t LastSpace = Name.rfind(' ', Name.size() - 2);
			const std::string Last = Name.substr(LastSpace);
			if (Plain.find(First) != std::string::npos) { Score = 4; }
			else if (Plain.find(Last) != std::string::npos) { Score = 2; }
		}
		if (Score > 0 && KnowsOf(Me, Other)) { Score += Me.Ties.count(Other.Id) ? 2 : 1; }
		if (Score > BestScore) { BestScore = Score; Best = Other.Id; }
	}
	return Best;
}

// A name in "my name is Jake", "call me Jake" or a bare "I'm Jake". Empty if there is none.
std::string NameIn(const std::string& Line, bool bAskedForName)
{
	const std::string Low = LowerText(Line);
	size_t From = std::string::npos;
	bool bWeak = false;
	for (const char* Start : {"my name is ", "my name's ", "name's ", "names ", "call me ", "the name is "})
	{
		const size_t At = Low.find(Start);
		if (At != std::string::npos) { From = At + std::string(Start).size(); break; }
	}
	if (From == std::string::npos)
	{
		for (const char* Start : {"i'm ", "im ", "i am ", "it's ", "its "}) { if (Low.rfind(Start, 0) == 0) { From = std::string(Start).size(); bWeak = true; break; } }
		if (From == std::string::npos && bAskedForName) { From = 0; bWeak = true; }
	}
	if (From == std::string::npos) { return std::string(); }
	std::string Out;
	int Words = 0;
	bool bCapital = true;
	for (size_t At = From; At < Line.size() && Words < 3;)
	{
		size_t End = At;
		while (End < Line.size() && (std::isalpha(static_cast<unsigned char>(Line[End])) || static_cast<unsigned char>(Line[End]) > 127 || Line[End] == '-')) { ++End; }
		if (End == At) { break; }
		const std::string Word = Line.substr(At, End - At);
		if (Words > 0 && !std::isupper(static_cast<unsigned char>(Word[0]))) { bCapital = false; break; } // "call me Jake if you want"
		if (Words == 0) { bCapital = std::isupper(static_cast<unsigned char>(Word[0])) != 0; }
		Out += (Words ? " " : "") + Word;
		++Words;
		At = End;
		if (At < Line.size() && Line[At] == ' ') { ++At; } else { break; }
	}
	const std::string Plain = PlainWords(Out);
	if (Out.size() < 2 || Out.size() > 30 || StartsAny(Plain, {"a", "an", "the", "not", "no", "yes", "yeah", "nope", "sorry", "fine", "good", "okay", "ok", "why", "what", "who", "none", "hey", "hi", "hello", "just", "here", "looking", "new",
		"nobody", "tired", "hungry", "bored", "broke", "sure", "maybe", "nothing", "never", "forget", "well", "great", "lost", "later", "whatever", "you", "your", "i", "im", "my", "it", "its", "that", "thats", "does", "do", "is", "how"})) { return std::string(); }
	if (bWeak && !(bCapital || (bAskedForName && CountWords(PlainWords(Line)) == 1))) { return std::string(); }
	Out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Out[0])));
	return Out;
}

// "I work at the library" -> "you work at the library"
std::string TurnAround(const std::string& Line)
{
	static const std::map<std::string, std::string> Swap = {{"i", "you"}, {"i'm", "you're"}, {"im", "you're"}, {"i've", "you've"}, {"ive", "you've"}, {"i'd", "you'd"}, {"i'll", "you'll"},
		{"my", "your"}, {"mine", "yours"}, {"me", "you"}, {"myself", "yourself"}, {"am", "are"}, {"was", "were"}, {"we", "you all"}, {"our", "your"}};
	std::string Out, Word;
	const auto Flush = [&]()
	{
		const auto Found = Swap.find(LowerText(Word));
		Out += Found == Swap.end() ? Word : Found->second;
		Word.clear();
	};
	for (char Letter : Line)
	{
		if (std::isalpha(static_cast<unsigned char>(Letter)) || Letter == '\'') { Word += Letter; }
		else { Flush(); Out += Letter; }
	}
	Flush();
	while (!Out.empty() && (Out.back() == '.' || Out.back() == '!' || Out.back() == '?' || Out.back() == ' ')) { Out.pop_back(); }
	return Out;
}

struct Meaning
{
	Topic About = Topic::Unknown;
	PersonId Who = Nobody;
	Deed What = Deed::Count;
	bool bQuestion = false;
	bool bHostile = false; // blames a whole people for something
	std::string Name; // the player gave their own
};

Meaning Understand(const Sim& World, const Npc& Me, const TalkState& State, const std::string& Line)
{
	const std::string T = PlainWords(Line);
	Meaning Out;
	Out.What = DeedIn(T);
	Out.Who = PersonIn(World, Me, T);
	Out.bQuestion = Line.find('?') != std::string::npos
		|| StartsAny(T, {"who", "whos", "what", "whats", "where", "wheres", "when", "why", "how", "hows", "did", "do", "does", "is", "are", "can", "could", "would", "will", "have", "has", "was", "were", "any", "know", "tell me", "seen", "heard"});
	const auto Is = [&Out](Topic About) { Out.About = About; return Out; };
	const bool bYou = SaysAny(T, {"you", "your", "youre", "ya", "u"});

	// How it is said comes first: a threat is a threat whatever else is in the line.
	if (SaysAny(T, {"kill you", "shoot you", "hurt you", "stab you", "break your", "or else", "hands up", "give me the money", "give me your money", "give me all", "empty the register", "youre dead", "beat you", "watch your back",
		"end you", "burn your", "youll regret", "dont make me", "ill kill", "gonna kill", "this is a robbery", "stick em up"})) { return Is(Topic::Threat); }
	if (SaysAny(T, {"fuck you", "screw you", "shut up", "hate you", "piece of shit", "piece of trash", "go to hell"})
		|| (SaysAny(T, {"idiot", "stupid", "loser", "ugly", "moron", "dumb", "asshole", "bitch", "jerk", "pathetic", "worthless", "coward", "bastard", "dumbass"}) && (Out.Who == Nobody || bYou) && !StartsAny(T, {"am i", "that was", "im", "i was", "i am"})))
	{
		return Is(Topic::Insult);
	}
	// The town is angry at a government. It won't take it out on anybody's religion.
	if (SaysAny(T, {"jew", "jews", "jewish", "zionist", "zionists", "muslim", "muslims", "arab", "arabs"}))
	{
		Out.bHostile = Out.What != Deed::Count || SaysAny(T, {"blame", "because of", "fault", "control", "controls", "run", "runs", "own", "owns", "behind", "hate", "started", "did this", "get rid", "kick out", "money", "dirty", "evil"});
		return Is(Topic::Blame);
	}
	Out.Name = NameIn(Line, State.Asked == "name");
	if (!Out.Name.empty()) { return Is(Topic::MyName); }

	// Following up on what they just said.
	if (State.LastEvent)
	{
		if (SaysAny(T, {"who told you", "who said", "how do you know", "who did you hear", "says who", "where did you hear"})) { return Is(Topic::WhoSaid); }
		if (SaysAny(T, {"when was", "when did", "how long ago", "since when"}) || T == " when ") { return Is(Topic::WhenWasIt); }
		if (SaysAny(T, {"are you sure", "you sure", "is that true", "for real", "seriously", "really", "no way"}) && CountWords(T) <= 6) { return Is(Topic::AreYouSure); }
	}
	if (SaysAny(T, {"what else", "anything else", "anyone else", "tell me more", "go on", "keep going", "and then", "more about that"})) { return Is(Topic::More); }

	if (SaysAny(T, {"sorry", "apologize", "apologies", "forgive me", "my bad", "my fault", "make it up to you"})) { return Is(Topic::Sorry); }
	if (SaysAny(T, {"secret", "secrets", "hiding something", "are you hiding", "not telling me"})) { return Is(Topic::Secret); }
	if (SaysAny(T, {"weed", "pot", "coke", "cocaine", "pills", "drugs", "hookup", "hook up", "dealer", "plug", "score"}) && Out.What != Deed::Dealing) { return Is(Topic::Drugs); }
	if (Out.Who == Nobody && SaysAny(T, {"why are you mad", "why are you angry", "why wont you", "whats your problem", "what did i do", "why do you hate", "why dont you like", "why are you scared", "why are you afraid", "are you mad", "are you scared", "are you afraid", "whats wrong"})) { return Is(Topic::WhyCold); }
	if (SaysAny(T, {"think of me", "think about me", "like me", "trust me", "remember me", "know me", "heard about me", "say about me", "know who i am", "remember about me", "my name"})) { return Is(SaysAny(T, {"can trust me", "you can trust"}) ? Topic::Trust : Topic::AboutMe); }

	if (StartsAny(T, {"i", "im", "ive", "ill", "my"}) && !Out.bQuestion && Out.Who == Nobody && Out.What != Deed::Count) { return Is(Topic::SelfFact); } // "I robbed a store once"
	if (Out.What >= Deed::Dealing && Out.What != Deed::Count)
	{
		if (SaysAny(T, {"you rob", "you robbed", "you steal", "you stole", "you kill", "you killed", "you hurt", "you beat", "you attacked", "you attack", "you break", "you broke", "you kidnap", "you kidnapped", "it was you", "you did it", "you threatened"})
			&& !SaysAny(T, {"would you", "will you", "could you"})) { return Is(Topic::Accused); }
		if (SaysAny(T, {"would you", "will you", "could you", "want to", "wanna", "lets", "help me", "place to rob", "how do i", "how to", "should i", "going to", "gonna"}) && !SaysAny(T, {"who"})) { return Is(Topic::CrimeTalk); }
	}
	if (Out.Who == Nobody && SaysAny(T, {"war", "wars", "israel", "tax", "taxes", "government", "washington", "congress", "president", "senator", "politics", "protest", "protests", "the march", "marches", "revolution", "revolt", "uprising", "troops", "soldiers", "army", "federal", "curfew",
		"barricade", "barricades", "committee", "checkpoint", "vail", "strand", "stand with the town"})) { return Is(Topic::Politics); }
	if (Out.Who != Nobody)
	{
		if (SaysAny(T, {"where is", "wheres", "where can i find", "where does", "looking for", "find", "seen"})) { return Is(Topic::WhereIs); }
		if (SaysAny(T, {"dangerous", "afraid of", "scared of", "trust", "safe", "watch out for", "bad news", "worried about"})) { return Is(Topic::Danger); }
		if (Out.What != Deed::Count) { return Is(Out.bQuestion || SaysAny(T, {"who", "what happened"}) ? Topic::Whodunit : Topic::Claim); }
		return Is(Topic::Person);
	}
	if (SaysAny(T, {"police", "cops", "cop", "the law", "sheriff"}) && Out.What == Deed::Count) { return Is(Topic::Police); }
	if (SaysAny(T, {"need anything", "anything you need", "what do you need", "need something", "can i help", "i can help", "help you out", "help you with", "do you a favor", "do for you", "want anything", "get you anything"}) && (bYou || SaysAny(T, {"i", "anything"}))) { return Is(Topic::Needs); }
	if (SaysAny(T, {"need a job", "need work", "looking for work", "looking for a job", "honest work", "hiring", "any work", "any jobs", "job for me", "work for me", "find a job", "get a job", "where can i work", "make some money", "make money", "work together", "need a hand"})) { return Is(Topic::FindWork); }
	if (SaysAny(T, {"news", "whats new", "what happened", "going on", "hear anything", "heard anything", "any gossip", "gossip", "rumors", "word on the street", "seen anything", "see anything", "whats up around"})) { return Is(Topic::News); }
	if (Out.What != Deed::Count && (Out.bQuestion || SaysAny(T, {"who"}))) { return Is(Topic::Whodunit); }

	if (SaysAny(T, {"dangerous", "bad news"}) && Out.bQuestion && State.LastPerson != Nobody) { Out.Who = State.LastPerson; return Is(Topic::Danger); }
	if (SaysAny(T, {"trust you"})) { return Is(Topic::Trust); }
	if (SaysAny(T, {"how old", "your age"})) { return Is(Topic::Age); }
	if (SaysAny(T, {"this town", "living here", "live here", "this place", "around here like", "here long", "boring here"})) { return Is(Topic::Town); }
	if (SaysAny(T, {"illegal", "criminal", "break the law", "broke the law", "been arrested", "been to jail", "been to prison"}) && bYou) { return Is(Topic::Accused); }
	if (SaysAny(T, {"youre lying", "you lie", "liar", "bullshit", "thats a lie", "i dont believe you"})) { return Is(Topic::AreYouSure); }
	if ((T == " why " || T == " why not " || T == " how come " || T == " why is that " || T == " what do you mean ") && State.Turns > 0) { return Is(Topic::Why); }
	if (SaysAny(T, {"who are you", "your name", "whats your name", "about yourself", "about you"})) { return Is(SaysAny(T, {"name"}) ? Topic::TheirName : Topic::Who); }
	if (SaysAny(T, {"how are you", "how are things", "hows it going", "how you doing", "how are ya", "how have you been", "how do you feel", "you okay", "are you ok", "are you okay", "you alright", "hows life", "hows your day", "how was your day", "whats up", "what up", "sup", "how you been", "how goes it"})) { return Is(Topic::Feeling); }
	if (SaysAny(T, {"what are you doing", "what are you up to", "what you up to", "what brings you", "busy right now", "where are you going", "where are you headed", "what are you doing here"})) { return Is(Topic::Now); }
	if (SaysAny(T, {"grow up", "your past", "your story", "your life", "used to", "when you were", "how long have you", "from here", "you from", "born"})) { return Is(Topic::Past); }
	if (SaysAny(T, {"you want", "your dream", "your goal", "your plans", "dream", "hoping for", "after in life", "want out of life", "want in life"}) && bYou) { return Is(Topic::Goal); }
	if (SaysAny(T, {"what do you do", "your job", "do for a living", "you work", "do you do", "hows work", "your work"})) { return Is(SaysAny(T, {"for fun", "do for fun"}) ? Topic::Tastes : Topic::Work); }
	if (SaysAny(T, {"for fun", "you like", "you into", "your hobby", "hobbies", "your favorite", "you enjoy", "you hate", "cant stand"})) { return Is(Topic::Tastes); }
	if (SaysAny(T, {"your family", "family", "married", "kids", "brother", "sister", "wife", "husband", "friends", "siblings", "your boss"}) && (bYou || Out.bQuestion)) { return Is(Topic::Family); }
	if (SaysAny(T, {"lend me", "loan me", "spare some", "need money", "give me money", "borrow", "some cash"})) { return Is(Topic::Money); }
	if (SaysAny(T, {"hungry", "something to eat", "eat", "food"})) { return Is(Topic::Food); }
	if (SaysAny(T, {"place to stay", "place to sleep", "somewhere to sleep", "sleep", "crash tonight", "a room", "rent", "apartment", "need a bed", "motel"})) { return Is(Topic::Bed); }
	if (SaysAny(T, {"weather", "raining", "rain", "snow", "cold out", "hot out", "nice day", "nice out"})) { return Is(Topic::Weather); }
	if (SaysAny(T, {"what time", "whats the time", "what day", "time is it"})) { return Is(Topic::Time); }
	if (SaysAny(T, {"joke", "make me laugh", "something funny"})) { return Is(Topic::Joke); }
	if (SaysAny(T, {"advice", "any tips", "what should i do", "what would you do", "help me out", "need help", "help me"})) { return Is(Topic::Advice); }
	if (SaysAny(T, {"beautiful", "handsome", "gorgeous", "cute", "pretty", "sexy", "hot", "go out with me", "date me", "a date", "love you", "kiss", "miss you", "your eyes", "your smile", "buy you a drink"}) && bYou) { return Is(Topic::Flirt); }
	if (SaysAny(T, {"thanks", "thank you", "thank", "appreciate", "appreciated"})) { return Is(Topic::Thanks); }
	if (SaysAny(T, {"bye", "goodbye", "see you", "see ya", "gotta go", "got to go", "have to go", "later", "take care", "good night", "goodnight", "im leaving", "talk later"})) { return Is(Topic::Bye); }
	if (SaysAny(T, {"nice", "cool", "awesome", "respect", "good job", "well done", "youre great", "youre good", "impressive", "good for you", "proud of you", "love it", "sounds good", "youre kind", "youre funny"}) && CountWords(T) <= 9) { return Is(Topic::Praise); }
	if (State.Asked.empty())
	{
		if (StartsAny(T, {"yes", "yeah", "yep", "sure", "of course", "ok", "okay", "right", "true", "i guess"}) && CountWords(T) <= 5) { return Is(Topic::Yes); }
		if (StartsAny(T, {"no", "nope", "nah", "not really", "never"}) && CountWords(T) <= 5) { return Is(Topic::No); }
	}
	if (StartsAny(T, {"hi", "hey", "hello", "yo", "good morning", "good evening", "good afternoon", "morning", "evening", "howdy"})) { return Is(Topic::Hello); }
	// Anything that touches what they love, such as "teach me to fish" to a man who fishes.
	const std::string Likes = PlainWords(Me.Likes);
	for (size_t At = 0; At + 1 < Likes.size();)
	{
		const size_t End = Likes.find(' ', At + 1);
		const std::string Word = Likes.substr(At, std::min<size_t>(End - At, 6)); // " fishin" and " fish" share " fish"
		if (End - At > 4 && Word != " good" && Word != " easy" && T.find(Word.substr(0, 5)) != std::string::npos) { return Is(Topic::Tastes); }
		At = End;
	}
	if (!Out.bQuestion && (!State.Asked.empty() || (StartsAny(T, {"i", "im", "ive", "my"}) && CountWords(T) >= 3))) { return Is(Topic::SelfFact); }
	return Out;
}

// Putting an answer together

// One person's side of a conversation, with everything needed to build a line.
struct Mind
{
	Sim& World;
	const Npc& Me;
	const PersonId Speaker;
	TalkState& State;
	const Player* Human;
	Opinion View;
	Reaction Mood;

	Mind(Sim& InWorld, const Npc& InMe, PersonId InSpeaker, TalkState& InState)
		: World(InWorld), Me(InMe), Speaker(InSpeaker), State(InState), Human(InWorld.FindPlayer(InSpeaker)), View(InWorld.OpinionOf(InMe.Id, InSpeaker)), Mood(InWorld.ReactTo(InMe.Id, InSpeaker)) {}

	// The first line not used in this conversation. Which one comes first differs by person and by hour.
	std::string Pick(const std::vector<std::string>& Options) const
	{
		const size_t Count = Options.size();
		const size_t From = static_cast<size_t>(Me.Id * 7 + World.Hour() * 3 + State.Turns) % Count;
		for (size_t Step = 0; Step < Count; ++Step)
		{
			const std::string& Option = Options[(From + Step) % Count];
			if (!State.Said.count(Option)) { State.Said.insert(Option); return Option; }
		}
		return "Like I said. " + Options[From];
	}

	bool IsWarm() const { return View.Trust >= OpenUpTrust || Me.CrewOf == Speaker; }
	bool IsLoving() const
	{
		if (!Human) { return false; }
		const auto Tie = Human->Bonds.find(Me.Id);
		return Tie != Human->Bonds.end() && (Tie->second.Stage != static_cast<int>(Romance::None) || Tie->second.Love >= 30);
	}

	// Own written line first, then the general ones.
	std::string Own(Topic About, const std::vector<std::string>& Rest, const std::string& Person = std::string()) const
	{
		const std::string Mine = OwnWords(Me.Name, About, Person);
		if (!Mine.empty() && !State.Said.count(Mine)) { State.Said.insert(Mine); return Mine; }
		return Pick(Rest);
	}

	std::string Call(PersonId Who) const
	{
		if (Who == Speaker) { return "you"; }
		if (Who == Me.Id) { return "me"; }
		const auto Tie = Me.Ties.find(Who);
		if (Tie != Me.Ties.end() && Tie->second != "friend" && Tie->second != "employee") { return "my " + Tie->second + " " + FirstOf(World.NameOf(Who)); }
		return FirstOf(CallName(World, Me.Id, Who));
	}

	std::string When(const Memory& Known) const
	{
		const int Ago = World.Hour() - Known.Hour;
		if (Ago <= 0) { return "just now"; }
		if (Ago < 4) { return "a little while ago"; }
		if (Ago < World.Hour() % 24 + 1) { return "earlier today"; }
		if (Ago < World.Hour() % 24 + 25) { return "yesterday"; }
		return Ago < 24 * 8 ? std::to_string((Ago + 12) / 24) + " days ago" : "a while back";
	}

	// "Nix robbed my brother Marcus"
	std::string Deeds(const Memory& Known) const
	{
		const std::string Actor = Known.Actor == Nobody ? "somebody" : Known.Actor == Me.Id ? "I" : Call(Known.Actor);
		const bool bTarget = Known.Target != Nobody;
		const std::string Target = bTarget ? Call(Known.Target) : std::string("somebody");
		const std::string Spot = Known.Target == Me.Id ? "my place" : Known.Target == Speaker ? "your place" : bTarget ? Target + "'s place" : "a house";
		switch (Known.What)
		{
		case Deed::Kindness: return Actor + (bTarget ? " did right by " + Target : std::string(" did somebody a good turn"));
		case Deed::Insult: return Actor + " insulted " + Target;
		case Deed::Threat: return Actor + " threatened " + Target;
		case Deed::Dealing: return Actor + (Known.Actor == Speaker ? " were dealing" : " was dealing");
		case Deed::Extortion: return Actor + (Known.Actor == Speaker ? " are making " : " is making ") + Target + " pay to be left alone";
		case Deed::Burglary: return Actor + " broke into " + Spot;
		case Deed::Robbery: return Actor + (bTarget ? " robbed " + Target : std::string(" pulled a robbery"));
		case Deed::Hurt: return Actor + " beat up " + Target;
		case Deed::Kidnap: return Actor + " kidnapped " + Target;
		case Deed::Kill: return Actor + " killed " + Target;
		default: return Actor + " did something to " + Target;
		}
	}

	static std::string Capital(std::string Text)
	{
		if (!Text.empty()) { Text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Text[0]))); }
		return Text;
	}

	std::string HowKnown(const Memory& Known) const
	{
		if (Known.How == Source::DoneToMe) { return "It happened to me. I was there."; }
		if (Known.How == Source::Saw) { return "I saw it with my own eyes."; }
		const std::string From = Call(Known.ToldBy);
		if (Known.Certainty < 0.6f) { return Capital(From) + " told me, and " + (Known.ToldBy == Nobody ? "they" : "who knows who told them") + ". So take it with a grain of salt."; }
		return Capital(From) + " told me.";
	}

	const Memory* FindEvent(int Event) const
	{
		for (const Memory& Known : Me.Memories) { if (Known.EventId == Event) { return &Known; } }
		return nullptr;
	}

	// The worst thing they know this player did.
	const Memory* Worst() const
	{
		const Memory* Best = nullptr;
		for (const Memory& Known : Me.Memories)
		{
			if (Known.Actor != Speaker || Known.What < Deed::Insult) { continue; }
			if (!Best || Known.What > Best->What || (Known.What == Best->What && Known.Hour > Best->Hour)) { Best = &Known; }
		}
		return Best;
	}

	std::string Grievance() const
	{
		const Memory* Bad = Worst();
		if (!Bad) { return View.Trust < -5.f ? "You know what you're like. So do I." : "Nothing's wrong. Why, should something be?"; }
		State.LastEvent = Bad->EventId;
		State.ToldEvents.insert(Bad->EventId);
		if (Bad->How == Source::DoneToMe) { return Pick({Capital(Deeds(*Bad)) + ". I haven't forgotten it.", "After " + When(*Bad) + "? " + Capital(Deeds(*Bad)) + ". What did you expect?"}); }
		if (Bad->How == Source::Saw) { return Capital(Deeds(*Bad)) + ". I was standing right there."; }
		return "I heard " + Deeds(*Bad) + ". " + HowKnown(*Bad);
	}

	enum class Openness { Tells, Scared, Hides, Loyal, Official };
	Openness WillTell(const Memory& Known) const
	{
		if (Known.Actor != Nobody && Known.Actor == Me.CrewOf && Known.Actor != Speaker) { return Openness::Loyal; }
		const auto Tie = Me.Ties.find(Known.Actor);
		if (Tie != Me.Ties.end() && Known.What >= Deed::Dealing && Me.Personality.Loyalty > 0.5f && View.Trust < 40.f) { return Openness::Loyal; }
		if (IsWarm() || Known.Target == Me.Id) { return Openness::Tells; }
		if (Me.Job == Role::Cop && Known.What >= Deed::Dealing) { return Openness::Official; }
		if (Known.What >= Deed::Threat && Me.Personality.Bravery < 0.35f) { return Openness::Scared; }
		if (Known.What >= Deed::Dealing && Me.Personality.Honesty < 0.35f) { return Openness::Hides; }
		return Openness::Tells;
	}

	// Says what they know about one event, or gets out of saying it.
	std::string Report(const Memory& Known) const
	{
		State.LastEvent = Known.EventId;
		State.ToldEvents.insert(Known.EventId);
		State.LastPerson = Known.Actor;
		if (Known.Actor == Speaker && Known.What >= Deed::Insult)
		{
			if (Known.How == Source::DoneToMe) { return Capital(Deeds(Known)) + ". You want me to tell you about it?"; }
			return "Funny you should ask. " + std::string(Known.How == Source::Heard ? "I heard " : "I saw it. ") + (Known.How == Source::Heard ? Deeds(Known) : Capital(Deeds(Known))) + ".";
		}
		switch (WillTell(Known))
		{
		case Openness::Scared: State.LastEvent = 0; return Pick({"I didn't see anything. Please don't ask me that.", "I don't want to get mixed up in it. I'm sorry.", "People who talk about that sort of thing get hurt."});
		case Openness::Hides: State.LastEvent = 0; return Pick({"Quiet as a church around here. Why, who's asking?", "I might know something. I might not. We're not that close yet.", "Maybe I heard something. What's it worth to you?"});
		case Openness::Loyal: State.LastEvent = 0; return Pick({"You won't get that from me.", "I look after my own. Ask somebody else.", "Next question."});
		case Openness::Official: State.LastEvent = 0; return Pick({"I can't talk about an open case. If you saw something, though, I'm listening.", "That's police business. Unless you were there?"});
		default: break;
		}
		const std::string What = Deeds(Known);
		std::string Out;
		if (Known.How == Source::DoneToMe) { Out = Capital(What) + ", " + When(Known) + "."; }
		else if (Known.How == Source::Saw) { Out = Pick({"I saw it myself. ", "I was there. "}) + Capital(What) + ", " + When(Known) + "."; }
		else { Out = Pick({"Word is, ", "I heard ", "People are saying "}) + What + ", " + When(Known) + "."; }
		if (Known.Target != Me.Id && Me.Ties.count(Known.Target) && Known.What >= Deed::Threat) { Out += Me.Personality.Temper > 0.5f ? " And somebody's going to answer for it." : " I can't stop thinking about it."; }
		else if (Known.What == Deed::Kill) { Out += " I still can't believe it."; }
		return Out;
	}

	// The biggest thing worth telling that has not come up yet.
	const Memory* BestStory() const
	{
		const Memory* Best = nullptr;
		for (const Memory& Known : Me.Memories)
		{
			if (State.ToldEvents.count(Known.EventId) || (Known.Actor == Speaker && Known.What == Deed::Kindness) || World.Hour() - Known.Hour > 24 * 14) { continue; }
			if (!Best || Known.What > Best->What || (Known.What == Best->What && Known.Hour > Best->Hour)) { Best = &Known; }
		}
		return Best;
	}

	std::string News() const
	{
		if (HasQuirk(Me, Quirk::TightLipped) && !IsWarm()) { return Pick({"I mind my own business.", "If I had any, I'd keep it to myself.", "Ask somebody who likes to talk."}); }
		if (const Memory* Story = BestStory())
		{
			const std::string First = Report(*Story);
			const Memory* Next = State.LastEvent && HasQuirk(Me, Quirk::Gossip) ? BestStory() : nullptr;
			return Next && WillTell(*Next) == Openness::Tells ? First + " And that's not even the best part. " + Report(*Next) : First;
		}
		if (!State.ToldEvents.empty()) { return Pick({"That's all I've got.", "Isn't that enough for one day?", "Nothing else worth repeating."}); }
		if (World.Uprising().Stage && World.Uprising().Stage <= static_cast<int>(UnrestStage::Occupied)) { return Pick(World.PoliticsOf(Me.Id)); }
		return Pick({"Nothing much. It's a quiet town, most days.", "Haven't heard a thing. You tell me.", "Same as always. Somebody's dog got out, somebody's cousin got married."});
	}

	// "who robbed Marcus", "did Nix kill anyone", "who got killed"
	std::string Whodunit(const Meaning& Said) const
	{
		const Memory* Best = nullptr;
		for (const Memory& Known : Me.Memories)
		{
			if (Said.Who != Nobody && Known.Actor != Said.Who && Known.Target != Said.Who) { continue; }
			const bool bTheft = (Known.What == Deed::Robbery || Known.What == Deed::Burglary) && (Said.What == Deed::Robbery || Said.What == Deed::Burglary);
			if (Known.What != Said.What && !bTheft) { continue; }
			if (!Best || Known.Hour > Best->Hour) { Best = &Known; }
		}
		if (Best) { return Report(*Best); }
		if (Said.Who != Nobody) { return Pick({"First I'm hearing of it.", "If something like that happened with " + Call(Said.Who) + ", nobody told me.", "I don't know anything about that."}); }
		return Pick({"I don't know. And I'd remember.", "Nobody's told me about anything like that.", "Not that I've heard."});
	}

	std::string AboutPerson(PersonId Who) const
	{
		const Npc* Other = World.FindNpc(Who);
		if (!Other) { return "Who?"; }
		State.LastPerson = Who;
		const std::string Name = FirstOf(Other->Name);
		// The dead are only dead to people who know it.
		for (const Memory& Known : Me.Memories) { if (Known.What == Deed::Kill && Known.Target == Who) { State.LastEvent = Known.EventId; return Pick({Name + " is dead. I don't want to talk about it.", "You haven't heard? " + Name + " is gone."}); } }
		if (!KnowsOf(Me, *Other)) { return Pick({Name + "? Heard the name. Couldn't tell you more than that.", "I don't really know " + Name + ".", "Can't say we've ever talked."}); }

		const Opinion Theirs = World.OpinionOf(Me.Id, Who);
		std::string Out;
		const auto Tie = Me.Ties.find(Who);
		if (Theirs.Trust <= -20.f) { Out = Pick({"Don't get me started on " + Name + ".", Name + "? I've got nothing nice to say."}); }
		else if (Theirs.Fear >= 25.f) { Out = Pick({Name + " scares me, honestly.", "I keep out of " + Name + "'s way."}); }
		else
		{
			std::vector<std::string> Rest;
			if (Tie != Me.Ties.end()) { Rest = {Name + "'s my " + Tie->second + ". I'd do a lot for them.", "My " + Tie->second + "? We get by. We look out for each other."}; }
			else if (Theirs.Trust >= 15.f) { Rest = {Name + "'s all right. Always treated me fairly.", "I like " + Name + ". Not everybody in town I can say that about."}; }
			else { Rest = {"I know " + Name + " to say hello to. That's about it.", Name + "? Keeps busy. We don't talk much."}; }
			Out = Own(Topic::Person, Rest, Other->Name);
		}
		// Back it up with the latest thing they know that person did.
		const Memory* Latest = nullptr;
		for (const Memory& Known : Me.Memories)
		{
			if (Known.Actor == Who && Known.What != Deed::Kindness && !State.ToldEvents.count(Known.EventId) && (!Latest || Known.What > Latest->What)) { Latest = &Known; }
		}
		if (Latest && WillTell(*Latest) == Openness::Tells)
		{
			State.LastEvent = Latest->EventId;
			State.ToldEvents.insert(Latest->EventId);
			Out += " " + std::string(Latest->How == Source::Heard ? "I heard " + Deeds(*Latest) : Capital(Deeds(*Latest))) + ", " + When(*Latest) + ".";
		}
		return Out;
	}

	std::string IsDangerous(PersonId Who) const
	{
		const Npc* Other = World.FindNpc(Who);
		if (!Other) { return "Not that I know of."; }
		State.LastPerson = Who;
		const std::string Name = FirstOf(Other->Name);
		const Memory* Bad = nullptr;
		for (const Memory& Known : Me.Memories) { if (Known.Actor == Who && Known.What >= Deed::Threat && (!Bad || Known.What > Bad->What)) { Bad = &Known; } }
		if (Bad && WillTell(*Bad) == Openness::Tells)
		{
			State.LastEvent = Bad->EventId;
			State.ToldEvents.insert(Bad->EventId);
			return std::string(Bad->How == Source::Heard ? "From what I hear, " : "Well, ") + Deeds(*Bad) + ". So you tell me.";
		}
		if (!KnowsOf(Me, *Other)) { return "I don't know " + Name + " well enough to say."; }
		const auto Tie = Me.Ties.find(Who);
		if (Tie != Me.Ties.end() && Tie->second != "boss") { return Name + "? No. Not to anybody who's decent."; }
		const std::string Written = OwnWords(Me.Name, Topic::Person, Other->Name);
		if (!Written.empty() && !State.Said.count(Written)) { State.Said.insert(Written); return Written; }
		if (Other->Job == Role::Gangster) { return Pick({"Put it this way. I wouldn't owe " + Name + " anything.", "I'd watch my step around " + Name + ". That's free advice."}); }
		return World.OpinionOf(Me.Id, Who).Trust < -15.f ? "I wouldn't turn my back on " + Name + "." : Pick({Name + "? Harmless, as far as I know.", "I've never had any trouble with " + Name + "."});
	}

	std::string WhereIs(PersonId Who) const
	{
		const Npc* Other = World.FindNpc(Who);
		if (!Other) { return "Couldn't tell you."; }
		const std::string Name = FirstOf(Other->Name);
		for (const Memory& Known : Me.Memories) { if (Known.What == Deed::Kill && Known.Target == Who) { State.LastEvent = Known.EventId; return Name + " is dead. You won't find them anywhere."; } }
		if (!KnowsOf(Me, *Other)) { return "I don't know anybody by that name well enough to say."; }
		if (Me.Personality.Loyalty > 0.5f && Me.Ties.count(Who) && !IsWarm() && View.Fear > 5.f) { return "Why do you want to know where " + Name + " is?"; }
		if (!Other->Alive || Other->HeldBy != Nobody) { return Pick({"Haven't seen " + Name + " lately, now that you mention it.", "I don't know. It's been a while since " + Name + " turned up."}); }
		if (Other->Where == Me.Where)
		{
			// They know the hours people keep, not where everybody is this minute.
			const Plan Theirs = World.PlanOf(Who), Mine = World.PlanOf(Me.Id);
			const Duty* Job = Other->Duty >= 0 ? &Duties()[static_cast<size_t>(Other->Duty)] : nullptr;
			if (Theirs.What == Doing::Guarding || Theirs.What == Doing::Marching) { return Name + " is " + World.PlanText(Who) + ", last I saw."; }
			if (Theirs.At == Site::Elsewhere || (Theirs.What == Doing::Working && Theirs.At == Site::Block)) { return Name + " is at work, until " + HourWord(Theirs.Until) + "."; }
			if (Theirs.What == Doing::Working) { return Name + " is working, " + (Theirs.At == Site::Street ? std::string("somewhere along 5th Avenue") : std::string("over at ") + FactsOf(Theirs.At).Name) + ", until " + HourWord(Theirs.Until) + "."; }
			if (Theirs.At == Mine.At && Theirs.At != Site::Home && Theirs.At != Site::Street) { return "Right here. Turn around."; }
			if (World.IsHome(Who)) { return World.IsSleeping(Who) ? "In bed, if " + Name + " has any sense." : "Probably at home, this time of day."; }
			if (Job && World.Hour() % 2) { return "Off work, so your guess is as good as mine. " + Name + " is " + WithArticle(Job->Title) + ", and starts at " + HourWord(Job->Starts) + "."; }
			return Pick({"Around here somewhere. I saw " + Name + " not long ago.", "Not far. Take a walk around, you'll run into " + Name + "."});
		}
		// Only people close to them would know where they went.
		if (Me.Ties.count(Who) || Other->Job == Role::Cop) { return Other->Where == Place::Motel ? "Out at the motel, last I knew." : Other->Where == Place::City ? "In town, last I knew." : std::string("In the ") + ToText(Other->Where) + ", last I heard."; }
		return "Not around here today. Try the motel bar in the evening, everybody ends up there.";
	}

	std::string ToClaim(const Meaning& Said) const
	{
		const std::string Name = Call(Said.Who);
		for (const Memory& Known : Me.Memories)
		{
			if (Known.What != Said.What || (Known.Actor != Said.Who && Known.Target != Said.Who)) { continue; }
			State.LastEvent = Known.EventId;
			State.ToldEvents.insert(Known.EventId);
			if (Known.Actor == Speaker) { return "I know. And I know it was you."; }
			return "I know. " + Capital(Deeds(Known)) + ". " + HowKnown(Known);
		}
		const Opinion Theirs = World.OpinionOf(Me.Id, Said.Who);
		if (Me.Job == Role::Cop) { return "Did you see that yourself, or is it something you heard? It matters."; }
		if (Me.Ties.count(Said.Who) || Theirs.Trust >= 25.f) { return View.Trust > Theirs.Trust ? "I don't want to believe that about " + Name + ". But you've never lied to me." : Pick({Capital(Name) + " wouldn't do that. Who told you so?", "Careful. That's " + Name + " you're talking about."}); }
		if (Theirs.Trust <= -15.f) { return "Wouldn't surprise me one bit."; }
		return IsWarm() ? "Really? I'll keep my eyes open." : Pick({"That's a big thing to say about somebody.", "Huh. And you know that how?"});
	}

	const ToldFact* LastTold(const char* About) const
	{
		if (!Human) { return nullptr; }
		const auto Known = Human->Met.find(Me.Id);
		if (Known == Human->Met.end()) { return nullptr; }
		for (auto Fact = Known->second.Told.rbegin(); Fact != Known->second.Told.rend(); ++Fact) { if (Fact->About == About) { return &*Fact; } }
		return nullptr;
	}

	std::string AboutSpeaker() const
	{
		const ToldFact* Name = LastTold("name");
		std::string Out = Name ? "You're " + Name->Text + ". " : std::string();
		if (Me.CrewOf == Speaker) { return Out + "You pay on time and you don't yell. I've worked for worse."; }
		if (IsLoving()) { return Out + Pick({"You know what I think of you.", "I think about you more than I should."}); }
		const Memory* Bad = Worst();
		if (Bad && View.Trust < 5.f) { return Out + Grievance(); }
		for (const char* About : {"said", "work", "plans"})
		{
			const ToldFact* Fact = LastTold(About);
			if (!Fact || State.Said.count(Fact->Text)) { continue; }
			State.Said.insert(Fact->Text);
			return Out + "You told me " + (Fact->About == "plans" && LowerText(Fact->Text).rfind("i", 0) != 0 ? "your plan was \"" + Fact->Text + "\"" : TurnAround(Fact->Text)) + ". I remember things like that.";
		}
		if (View.Trust >= 25.f) { return Out + Pick({"You've been good to me. I don't forget that.", "You're one of the decent ones."}); }
		if (View.Respect >= 20.f) { return Out + "You get things done. People notice."; }
		return Out + Pick({"Just out of high school, trying to work out what's next. Am I close?", "I don't know you well enough to say yet.", "Jury's still out."});
	}

	std::string WorkOnOffer() const
	{
		const float Trust = View.Trust;
		if (Me.Wants.Kind == static_cast<int>(WishKind::Help)) { return AskFor(); }
		if (!Me.Work.empty() || Me.Job == Role::Gangster)
		{
			if (Me.Job == Role::Gangster || Trust >= OpenUpTrust) { return Pick({"As it happens, I could use somebody. Let's talk business.", "I might have something for you. You want to do business?"}); }
		}
		const int HourOfDay = World.Hour() % 24;
		std::vector<std::string> Leads;
		for (const Workplace& Work : Workplaces())
		{
			const std::string Hours = std::to_string(Work.Opens) + " to " + std::to_string(Work.Closes);
			if (Work.Boss && Me.Name == Work.Boss) { return std::string("I could use a ") + Work.Title + ", if you're serious. " + std::to_string(Work.Pay) + " dollars an hour."; }
			if (Human && Human->Felonies > 0 && Work.NoFelons) { continue; }
			Leads.push_back(Mind::Capital(Work.Name) + " needs a " + Work.Title + ". " + std::to_string(Work.Pay) + " an hour, hours are " + Hours + "."
				+ (Work.Skill > 0 ? " They'll want somebody who's worked before." : HourOfDay >= Work.Opens && HourOfDay < Work.Closes ? " They're open now." : ""));
		}
		return Pick(Leads);
	}

	// What they want these days, in their own words.
	std::string AskFor() const
	{
		const Wish& Asked = Me.Wants;
		const std::string Price = std::to_string(Asked.Pay) + " dollars";
		switch (static_cast<WishKind>(Asked.Kind))
		{
		case WishKind::Lunch: return Pick({"I haven't eaten all day. Buy me lunch and I'm yours.", "Lunch. And somebody to eat it with, if you're not busy."});
		case WishKind::Talk: return Pick({"This, mostly. Somebody to talk to.", "Just stand there a minute and let me complain. That'd do it."});
		case WishKind::Thing: return std::string("I've been looking all over for ") + Things()[static_cast<size_t>(Asked.What)].Name + ". If you ever come across one, I'd pay " + Price + ".";
		case WishKind::Loan: return "I hate to ask. I'm " + Price + " short until the end of the week. You'd get it back with a little on top.";
		case WishKind::Help: return std::string("I need a hand to ") + Chores()[static_cast<size_t>(Asked.What)].Doing + ", and I can't do it alone. There's " + Price + " in it for you.";
		default: return Pick({"I'm all right. Nice of you to ask, though.", "Nothing today. Ask me tomorrow."});
		}
	}

	// Their goal, said the way this kind of person would.
	std::vector<std::string> Hopes() const
	{
		struct Way { Quirk Of; const char* Before; const char* After; };
		static const Way Ways[] = {{Quirk::Gloomy, "I'd like to ", ". I won't, but I'd like to."}, {Quirk::Worrier, "I want to ", ", if nothing goes wrong first. Something will."}, {Quirk::HardWorker, "I'm going to ", ", and I'm not waiting on anybody."},
			{Quirk::TakesItEasy, "I'm going to ", ". Not today, obviously."}, {Quirk::Joker, "I want to ", ". And then I want to lie down."}, {Quirk::Shy, "It's silly. I'd like to ", ". Don't tell anyone."}, {Quirk::Cheerful, "I'm going to ", "! I can feel it."},
			{Quirk::Stubborn, "They all say I can't, so I'm going to ", "."}, {Quirk::Liar, "Oh, I could ", " tomorrow if I felt like it."}};
		std::vector<std::string> Out;
		for (const Way& Next : Ways) { if (HasQuirk(Me, Next.Of)) { Out.push_back(Next.Before + Me.Goal + Next.After); } }
		if (Out.empty()) { Out = {"Honestly? I want to " + Me.Goal + ".", "One day I'm going to " + Me.Goal + ". You'll see."}; }
		if (Me.GoalProgress >= 0.75f) { for (std::string& Line : Out) { Line += " I'm nearly there, too."; } }
		return Out;
	}

	std::vector<std::string> Wisdom() const
	{
		struct Saying { Quirk Of; const char* Text; };
		static const Saying List[] = {{Quirk::PennyPincher, "Never buy anything at full price. Never buy anything, if you can help it."}, {Quirk::ByTheBook, "Read the rules. Nobody does, and that's how they get you."}, {Quirk::Worrier, "Check the stove. Then go back and check it again."},
			{Quirk::ThrillSeeker, "Say yes, and work out the details on the way down."}, {Quirk::HardWorker, "Be early. It's that simple, and nobody does it."}, {Quirk::Generous, "Give things away. It comes back. Not the things, but something does."},
			{Quirk::HatesPolice, "Don't talk to the police. Not even about the weather."}, {Quirk::Gossip, "Don't tell anybody anything. Well, tell me. But nobody else."}, {Quirk::Loner, "Get a dog. They don't ask how your day was."}, {Quirk::HoldsGrudges, "Write it down. Who, what and when. You'll want it later."},
			{Quirk::Sharp, "Read what you sign. Twice."}, {Quirk::SelfFirst, "Look after yourself. Nobody else is going to."}, {Quirk::TakesItEasy, "Sit down more."}, {Quirk::Romantic, "Fall in love. It's terrible, and there's nothing better."}, {Quirk::Hothead, "Count to ten. It never works for me, but I hear good things."},
			{Quirk::BigSpender, "You can't take it with you, so get the good boots."}, {Quirk::Joker, "Always laugh at yourself first. Saves everybody else the trouble."}, {Quirk::Fearless, "Whatever you're scared of, go and stand next to it."}, {Quirk::MeanStreak, "Change your hair. That's a start."}};
		std::vector<std::string> Out;
		for (const Saying& Next : List) { if (HasQuirk(Me, Next.Of)) { Out.push_back(Next.Text); } }
		for (const char* Text : {"Eat, sleep, show up on time. The rest is luck.", "Don't trust anybody who's in a hurry."}) { if (Out.size() < 2) { Out.push_back(Text); } }
		return Out;
	}

	std::vector<std::string> Greetings(bool bKnown) const
	{
		std::vector<std::string> Out;
		for (int Has : Me.Quirks) { Out.push_back(FactsOf(static_cast<Quirk>(Has)).Hello); }
		if (Out.empty() || bKnown) { Out = {"Yeah? What is it?", "Hi. Can I help you?", "Hello there."}; }
		return Out;
	}

	std::vector<std::string> Moods() const
	{
		std::vector<std::string> Out;
		for (int Has : Me.Quirks) { Out.push_back(FactsOf(static_cast<Quirk>(Has)).Feeling); }
		if (Out.empty()) { Out = {"Can't complain. You?", "Getting by, same as everybody.", "Not bad. Busy."}; }
		return Out;
	}

	std::vector<std::string> Loves() const
	{
		std::vector<std::string> Out;
		for (int Has : Me.Interests) { const InterestFacts& Facts = Interests()[static_cast<size_t>(Has)]; Out.push_back(Capital(Facts.Name) + ". " + Facts.Line); }
		if (Out.empty()) { Out = {Capital(Me.Likes) + ". Don't get me started or we'll be here all day.", "I'm into " + Me.Likes + ". And I can't stand " + Me.Dislikes + "."}; }
		return Out;
	}

	std::vector<std::string> Living(const std::vector<std::string>& Rest) const { return Me.Trade >= 0 ? std::vector<std::string>{Trades()[static_cast<size_t>(Me.Trade)].Line} : Rest; }

	// A little of how they talk, for people without written lines. Not on every line, or it gets old.
	std::string InTheirVoice(std::string Text) const
	{
		if (Text.empty() || State.Turns % 3 != 1 || !OwnWords(Me.Name, Topic::Feeling).empty()) { return Text; }
		if (Me.Voice.find("weather") != std::string::npos) { return Text + (World.Hour() % 2 ? " Supposed to rain later, too." : " Nice out, at least."); }
		if (Me.Voice.find("tired") != std::string::npos) { return "Mm, sorry, long day. " + Text; }
		if (Me.Voice.find("joke") != std::string::npos) { return Text + " That'll be five dollars."; }
		return Text;
	}

	// Now and then they ask something back, and remember the answer.
	std::string AskBack()
	{
		if (!State.Asked.empty() || (Mood != Reaction::Normal && Mood != Reaction::Friendly) || State.Turns < 1 || State.Turns % 2 == 0) { return std::string(); }
		struct Question { const char* About; std::string Text; };
		for (const Question& Next : {Question{"name", "What do I call you, anyway?"}, Question{"plans", "So what are you going to do, now that school's done?"}, Question{"fun", "What do you do for fun around here?"}})
		{
			if (LastTold(Next.About) || State.Said.count(Next.Text)) { continue; }
			State.Said.insert(Next.Text);
			State.Asked = Next.About;
			return " " + Next.Text;
		}
		return std::string();
	}
};

void NoteFact(Sim& World, PersonId NpcId, PersonId SpeakerId, const std::string& About, const std::string& Text)
{
	Player* Human = World.FindPlayer(SpeakerId);
	if (!Human || Text.empty()) { return; }
	std::vector<ToldFact>& Told = Human->Met[NpcId].Told;
	// One answer per question. Things said in passing pile up, up to a point.
	Told.erase(std::remove_if(Told.begin(), Told.end(), [&](const ToldFact& Old) { return Old.Text == Text || (About != "said" && Old.About == About); }), Told.end());
	if (Told.size() >= MaxTold)
	{
		const auto Oldest = std::find_if(Told.begin(), Told.end(), [](const ToldFact& Old) { return Old.About == "said"; });
		Told.erase(Oldest == Told.end() ? Told.begin() : Oldest);
	}
	ToldFact Fact;
	Fact.Hour = World.Hour();
	Fact.About = About;
	Fact.Text = Text.substr(0, 140);
	while (!Fact.Text.empty() && Text.size() > 140 && (static_cast<unsigned char>(Text[Fact.Text.size()]) & 0xC0) == 0x80) { Fact.Text.pop_back(); }
	Told.push_back(Fact);
}

// People who won't have a normal conversation still answer, and say why.
bool AnswerCold(const Mind& Self, const Meaning& Said, std::string& Out)
{
	const Npc& Me = Self.Me;
	if (Me.HeldBy != Nobody)
	{
		if (Me.HeldBy == Self.Speaker) { Out = Said.About == Topic::Sorry ? "If you were sorry, you'd open that door." : Self.Pick({"Please. Just let me go home.", "People are looking for me by now.", "What do you want from me?", "I won't tell anyone. I swear."}); }
		else { Out = "Help me. Please, get me out of here."; }
		return true;
	}
	if (Self.Mood == Reaction::Normal || Self.Mood == Reaction::Friendly) { return false; }
	if (Said.About == Topic::Sorry)
	{
		const Memory* Bad = Self.Worst();
		if (Self.Mood == Reaction::Arrest) { Out = "Tell it to the judge."; }
		else if (Bad && Bad->What >= Deed::Hurt) { Out = "Sorry doesn't fix it. " + Mind::Capital(Self.Deeds(*Bad)) + "."; }
		else { Out = Self.Pick({"Words are cheap. We'll see.", "It'll take more than that. But all right, I heard you.", "Fine. Don't do it again."}); }
		return true;
	}
	if (Said.About == Topic::WhyCold || Said.About == Topic::AboutMe || Said.About == Topic::Trust || (Self.State.Turns > 0 && Said.About != Topic::Bye)) { Out = Self.Grievance(); if (Out.rfind("Like I said", 0) != 0) { return true; } }
	std::vector<std::string> Lines;
	const auto Mine = Me.Lines.find(Self.Mood);
	if (Mine != Me.Lines.end()) { Lines.push_back(Mine->second); }
	switch (Self.Mood)
	{
	case Reaction::Arrest: Lines.push_back("Stay right there. You're coming with me."); Lines.push_back("Save it. You can talk at the station."); break;
	case Reaction::Fight: Lines.push_back("You've got some nerve showing your face here."); Lines.push_back("We're past talking."); break;
	case Reaction::Flee: Lines.push_back("Please, just leave me alone."); Lines.push_back("Stay back. Please."); break;
	default: Lines.push_back("I've got nothing to say to you."); Lines.push_back("We're done here."); break;
	}
	Out = Self.Pick(Lines);
	return true;
}
}

std::string CallName(const Sim& World, PersonId NpcId, PersonId Who)
{
	const Player* Human = World.FindPlayer(Who);
	if (!Human) { return World.NameOf(Who); }
	const auto Known = Human->Met.find(NpcId);
	if (Known != Human->Met.end()) { for (const ToldFact& Fact : Known->second.Told) { if (Fact.About == "name") { return Fact.Text; } } }
	return "that kid who just finished high school";
}

std::string MoodText(const Sim& World, PersonId NpcId, PersonId SpeakerId)
{
	const Npc* Me = World.FindNpc(NpcId);
	if (!Me) { return std::string(); }
	const Opinion View = World.OpinionOf(NpcId, SpeakerId);
	if (Me->HeldBy == SpeakerId) { return "terrified of you"; }
	switch (World.ReactTo(NpcId, SpeakerId))
	{
	case Reaction::Arrest: return "wants to arrest you";
	case Reaction::Fight: return "furious with you";
	case Reaction::Flee: return "scared of you";
	case Reaction::Refuse: return "wants nothing to do with you";
	default: break;
	}
	if (const Player* Human = World.FindPlayer(SpeakerId))
	{
		const auto Tie = Human->Bonds.find(NpcId);
		if (Tie != Human->Bonds.end() && Tie->second.Stage == static_cast<int>(Romance::Married)) { return "married to you"; }
		if (Tie != Human->Bonds.end() && (Tie->second.Stage == static_cast<int>(Romance::Dating) || Tie->second.Love >= 30)) { return "sweet on you"; }
	}
	if (Me->CrewOf == SpeakerId) { return "works for you"; }
	if (View.Fear >= 12.f) { return "nervous around you"; }
	if (View.Trust <= -5.f) { return "wary of you"; }
	if (View.Trust >= 40.f) { return "trusts you"; }
	if (View.Trust >= OpenUpTrust) { return "likes you"; }
	return View.Trust >= 5.f ? "warming up to you" : "doesn't know you yet";
}

std::string OpenTalk(Sim& World, PersonId NpcId, PersonId SpeakerId, TalkState& State)
{
	State = TalkState();
	const Npc* Me = World.FindNpc(NpcId);
	Player* Human = World.FindPlayer(SpeakerId);
	if (!Me || !Me->Alive || !Human) { return std::string(); }
	Mind Self(World, *Me, SpeakerId, State);
	const bool bMet = Human->Met.count(NpcId) != 0;
	Acquaintance& Known = Human->Met[NpcId];
	const int Away = World.Hour() - Known.LastHour;
	++Known.Talks;
	Known.LastHour = World.Hour();

	std::string Cold;
	if (AnswerCold(Self, Meaning(), Cold)) { return Cold; }
	const ToldFact* Name = Self.LastTold("name");
	const std::string Hey = Name ? Name->Text + ". " : std::string();
	const std::string* Written = nullptr;
	const auto Mine = Me->Lines.find(Self.Mood);
	if (Mine != Me->Lines.end()) { Written = &Mine->second; }

	// Something they know about you matters more than small talk.
	const Memory* Bad = Self.Worst();
	if (Bad && Bad->What >= Deed::Threat && Self.View.Trust < 15.f && World.Hour() - Bad->Hour < 24 * 7)
	{
		State.LastEvent = Bad->EventId;
		State.ToldEvents.insert(Bad->EventId);
		return Bad->How == Source::Heard ? "I heard about you. They say " + Self.Deeds(*Bad) + "." : Mind::Capital(Self.Deeds(*Bad)) + ". So what do you want now?";
	}
	for (const Gig& Open : World.Gigs())
	{
		if (Open.Giver != NpcId || Open.Taker != SpeakerId) { continue; }
		if (Open.State == GigState::Done) { return Hey + "I heard it's done. Let's settle up."; }
		if (Open.State == GigState::Taken) { return Hey + "Is it done yet? What I asked you for?"; }
	}
	if (bMet && Away < 2) { return Self.Pick({"Back already?", "Forget something?", "You again. Go on."}); }
	if (bMet)
	{
		// Bring up something the player told them.
		for (auto Fact = Known.Told.rbegin(); Fact != Known.Told.rend(); ++Fact)
		{
			if (Fact->About == "name") { continue; }
			State.Said.insert(Fact->Text);
			const bool bSentence = StartsAny(PlainWords(Fact->Text), {"i", "im", "ive", "my"});
			if (Fact->About == "said" || bSentence) { return Hey + "I was thinking about what you said, that " + TurnAround(Fact->Text) + ". How's that going?"; }
			return Hey + (Fact->About == "plans" ? "How are those plans coming? \"" : "Still into it? \"") + Fact->Text + "\", you said.";
		}
		if (Away > 24 * 4) { return Hey + Self.Pick({"Haven't seen you in days.", "Thought you'd left town."}); }
	}
	const int Stirred = World.Uprising().Stage;
	if (Stirred >= static_cast<int>(UnrestStage::Protests) && Stirred <= static_cast<int>(UnrestStage::Occupied) && Me->Job != Role::Soldier && (Me->Id + World.Hour() / 24) % 3 == 0) { return Hey + Self.Pick(World.PoliticsOf(NpcId)); } // it's all anybody talks about
	if (Written) { State.Said.insert(*Written); return Hey + *Written; }
	return Hey + (Self.Mood == Reaction::Friendly ? Self.Pick({"Good to see you.", "Hey, you. How are things?"}) : Self.Pick(Self.Greetings(bMet)));
}

TalkResult HearLine(Sim& World, PersonId NpcId, PersonId SpeakerId, TalkState& State, const std::string& Line)
{
	TalkResult Out;
	const Npc* Me = World.FindNpc(NpcId);
	if (!Me || !Me->Alive) { return Out; }
	if (Player* Human = World.FindPlayer(SpeakerId)) { Human->Met[NpcId].LastHour = World.Hour(); }
	Meaning Said = Understand(World, *Me, State, Line);
	const std::string Plain = PlainWords(Line);
	const bool bRepeat = !State.Heard.insert(Plain).second;
	const std::string Asked = State.Asked;
	State.Asked.clear();
	const size_t Stories = State.ToldEvents.size();

	if (Said.About == Topic::Threat) { Out.PlayerTone = "threat"; }
	else if (Said.About == Topic::Insult || Said.bHostile) { Out.PlayerTone = "insult"; }
	else if (Said.About == Topic::Thanks || Said.About == Topic::Sorry || Said.About == Topic::Praise || SaysAny(Plain, {"please"})) { Out.PlayerTone = "kind"; }

	// What the game decides goes first: whether they let slip who is selling.
	const std::string Tip = World.AskAround(SpeakerId, NpcId, Line);
	Me = World.FindNpc(NpcId);
	Mind Self(World, *Me, SpeakerId, State);
	bool bAskBack = false;
	const auto Reply = [&]() -> std::string
	{
		if (Said.About == Topic::Threat)
		{
			if (Me->Job == Role::Soldier) { return "Step back. Hands where I can see them."; }
			if (Me->Job == Role::Cop) { return "You just threatened a police officer. Think very hard about your next word."; }
			if (Me->Personality.Bravery > 0.65f) { return Self.Pick({"You want to try it? I'm right here.", "Bigger people than you have said that to me."}); }
			return Self.Pick({"Easy. I don't want any trouble.", "Okay. Okay. Just calm down."});
		}
		if (Said.About == Topic::Insult)
		{
			if (Me->Personality.Temper > 0.6f) { return Self.Pick({"Say that again and we're done talking.", "Say it again. Closer, this time."}); }
			return Self.Pick({"That was uncalled for.", "Is that how you talk to people?", "Feel better now?"});
		}
		std::string Cold;
		if (AnswerCold(Self, Said, Cold)) { return Cold; }
		if (!Tip.empty()) { return Tip; }
		if (bRepeat && Said.bQuestion) { State.ToldEvents.clear(); return Self.Pick({"You already asked me that.", "Same answer as before.", "Are you testing me?"}); }

		bAskBack = true;
		const bool bWarm = Self.IsWarm();
		const Memory* Recent = State.LastEvent ? Self.FindEvent(State.LastEvent) : nullptr;
		// "What about him?" points back at the last person named.
		if (Said.About == Topic::Unknown && State.LastPerson != Nobody && World.FindNpc(State.LastPerson) && SaysAny(Plain, {"him", "her", "them", "he", "she", "they"})) { Said.About = Topic::Person; Said.Who = State.LastPerson; }
		switch (Said.About)
		{
		case Topic::Hello: return Self.Pick({"Hey.", "Hi yourself.", "Hello again."});
		case Topic::Bye: bAskBack = false; return Self.Mood == Reaction::Friendly ? Self.Pick({"Take care of yourself.", "Don't be a stranger."}) : Self.Pick({"See you around.", "Bye, then."});
		case Topic::Yes: return Self.Pick({"Thought so.", "All right.", "Good."});
		case Topic::No: return Self.Pick({"Fair enough.", "Suit yourself.", "Okay, then."});
		case Topic::Thanks: return Self.Pick({"Don't mention it.", "Any time.", "Sure."});
		case Topic::Praise: return bWarm ? Self.Pick({"You're all right, you know that?", "Stop it. No, go on."}) : Self.Pick({"That's nice of you to say.", "Well. Thanks."});
		case Topic::Sorry:
			if (const Memory* Bad = Self.Worst()) { return Self.Mood == Reaction::Friendly ? "It's behind us." : Mind::Capital(Self.Deeds(*Bad)) + ". But I appreciate you saying it."; }
			return Self.Pick({"What for? You haven't done anything to me.", "Nothing to be sorry about."});
		case Topic::Flirt:
			bAskBack = false;
			if (Self.IsLoving()) { return Self.Pick({"You always know what to say.", "Keep talking like that and I'll never get anything done."}); }
			if (Self.View.Trust < 5.f) { return Self.Pick({"Slow down. I don't even know you.", "Does that usually work?"}); }
			return Self.Pick({"Are you flirting with me?", "Ha. You've got some nerve. I kind of like it."});
		case Topic::Feeling:
		{
			const float* Needs = Me->Needs;
			if (Needs[static_cast<int>(Need::Safety)] > 0.6f) { return Self.Pick({"Jumpy, if I'm honest. I keep looking over my shoulder.", "I haven't been sleeping. Not after what happened."}); }
			if (Needs[static_cast<int>(Need::Money)] > 0.75f) { return Self.Pick({"Broke. Ask me again on payday.", "Bills. It's always bills."}); }
			if (Needs[static_cast<int>(Need::Company)] > 0.75f) { return Self.Pick({"Glad somebody stopped to ask. It's been quiet.", "Better now. I haven't talked to anyone all day."}); }
			if (Me->GoalDone && Me->Aim >= 0 && State.Said.insert(Me->GoalNews).second) { return "You didn't hear? It was in the paper. \"" + Me->GoalNews + "\""; }
			return Self.Own(Topic::Feeling, Self.Moods());
		}
		case Topic::Who: return "I'm " + FirstOf(Me->Name) + ". " + (Me->GoalDone && IsWritten(*Me) ? std::string("I look after myself.") : Self.Own(Topic::Work, Self.Living({World.JobText(NpcId).empty() ? std::string("I live around here.") : "I'm " + WithArticle(World.JobText(NpcId)) + ".", "Nobody special. Just a neighbor."})));
		case Topic::TheirName: return Self.Pick({Me->Name + ". And don't wear it out.", "It's " + Me->Name + "."});
		case Topic::Now:
		{
			if (Me->Where == Place::Jail || Me->Where == Place::Prison) { return "Me? I'm on vacation. What does it look like?"; }
			const Plan Mine = World.PlanOf(NpcId);
			const std::string There = FactsOf(Mine.At).Name;
			switch (Mine.What)
			{
			case Doing::Working: return Self.Pick({"Working. I'm on until " + HourWord(Mine.Until) + ".", "What does it look like? I'm working till " + HourWord(Mine.Until) + "."});
			case Doing::Eating: return Self.Pick({"Eating, or trying to. Pull up a chair if you like.", "I got hungry. It happens to me about three times a day."});
			case Doing::Shopping: return Self.Pick({"Just looking around.", "Shopping. I came in for one thing. You know how that goes."});
			case Doing::Drinking: return Self.Pick({"Having a drink. It's been a day.", "One drink. That's what I told myself, anyway."});
			case Doing::HavingFun: return Self.Pick({"Having some fun, for once.", "Killing time. It's better than sitting at home."});
			case Doing::Reading: return "Reading. Keep your voice down.";
			case Doing::Errand: return "Running an errand. The list never gets shorter.";
			case Doing::Praying: return "I came to sit quietly for a while. You should try it.";
			case Doing::Studying: return "Studying. Ask me again after the exam.";
			case Doing::Sitting: return Self.Pick({"Sitting. I'm good at it.", "Watching people go by. You're the best thing on so far."});
			case Doing::Strolling: return Self.Pick({"Out for a walk. It clears the head.", "Stretching my legs. Nowhere special."});
			case Doing::Guarding: return "Standing here until somebody tells me to stand somewhere else.";
			case Doing::Marching: return Self.Pick({"Marching. Grab a sign or get out of the way.", "What does it look like? I'm telling Washington what I think."});
			case Doing::Hiding: return "Keeping my head down for a night. You didn't see me here.";
			default: return Self.Pick({"Not much. I'm at home, aren't I?", "Nothing that can't wait a minute."});
			}
		}
		case Topic::Work:
			if (Me->Job == Role::Inmate) { return Self.Pick({"Work? I fold sheets for eleven cents an hour.", "I'm between careers. By about ten feet of concrete."}); }
			if (Me->Job == Role::Soldier) { return Self.Pick({"I stand where they tell me to stand.", "Army. Today it's a checkpoint. Last year it was a flood."}); }
			if (Me->Job == Role::Guard) { return "I count people, and I count them again. That's the job."; }
			if (Me->GoalDone && IsWritten(*Me)) { return "Things changed for me lately. " + Me->GoalNews; }
			if (!World.JobText(NpcId).empty())
			{
				const Duty& Job = Duties()[static_cast<size_t>(Me->Duty)];
				const std::string Hours = Mind::Capital(HourWord(Job.Starts)) + " to " + HourWord(Job.Ends);
				return Self.Own(Topic::Work, {"I'm " + WithArticle(World.JobText(NpcId)) + ". " + Hours + ".", Mind::Capital(WithArticle(World.JobText(NpcId))) + ". " + Hours + ", and it pays the bills."});
			}
			return Self.Own(Topic::Work, Self.Living({"I work, I come home, I do it again.", "Same place I've been for years. It pays the bills."}));
		case Topic::Goal:
			if (Me->GoalDone || OwnWords(Me->Name, Topic::Goal).empty()) { return Self.Pick(Self.Hopes()); }
			return Self.Own(Topic::Goal, {"I want to " + Me->Goal + "."});
		case Topic::Past:
			if (!bWarm) { return Self.Pick({"That's a long story, and we just met.", "Ask me when I know you better."}); }
			return Me->Backstory.empty() ? std::string("Not much to tell.") : Self.Pick({"People tell it like this. " + Me->Backstory, "Short version? " + Me->Backstory});
		case Topic::Tastes:
			if (SaysAny(Plain, {"hate", "cant stand", "dislike"})) { return "I can't stand " + Me->Dislikes + "."; }
			return Self.Own(Topic::Tastes, Self.Loves());
		case Topic::Family:
		{
			if (SaysAny(Plain, {"your boss"})) { return "Nobody. I answer to myself."; } // a real boss was found by name already
			for (const auto& Tie : Me->Ties)
			{
				const Npc* Other = World.FindNpc(Tie.first);
				if (Other && !State.Said.count(Other->Name)) { State.Said.insert(Other->Name); return Self.AboutPerson(Tie.first); }
			}
			return Self.Pick({"It's just me, mostly.", "Not much family left around here."});
		}
		case Topic::News: return Self.News();
		case Topic::More:
			if (State.Last == Topic::News || State.Last == Topic::Whodunit || State.Last == Topic::More || Recent) { return Self.News(); }
			if (State.Last == Topic::Person || State.Last == Topic::Family) { return "That's about all I've got on that."; }
			return Self.Own(Topic::Advice, {"What do you want to know?", "Ask me something, then."});
		case Topic::Whodunit: return Self.Whodunit(Said);
		case Topic::Person: return Self.AboutPerson(Said.Who);
		case Topic::WhereIs: return Self.WhereIs(Said.Who);
		case Topic::Claim: return Self.ToClaim(Said);
		case Topic::WhoSaid: return Recent ? Self.HowKnown(*Recent) : std::string("Who said what?");
		case Topic::WhenWasIt: return Recent ? Mind::Capital(Self.When(*Recent)) + "." : std::string("When was what?");
		case Topic::AreYouSure:
			if (!Recent) { return Self.Pick({"Believe what you like.", "Why would I lie to you?"}); }
			return Recent->How != Source::Heard ? "I know what I saw." : Recent->Certainty < 0.6f ? "No. It's been through a few people by now." : Mind::Capital(Self.Call(Recent->ToldBy)) + " has no reason to lie to me.";
		case Topic::Danger: return Self.IsDangerous(Said.Who);
		case Topic::Accused:
			if (Me->Job == Role::Cop) { return "Be careful what you accuse an officer of."; }
			if (Me->Personality.Temper > 0.6f) { return Self.Pick({"Who's been saying that? Give me a name.", "You'd better be able to prove that."}); }
			return Me->Personality.Honesty < 0.4f ? Self.Pick({"Me? That's quite a story.", "People say all kinds of things."}) : Self.Pick({"I did no such thing.", "Me? No. Who told you that?"});
		case Topic::CrimeTalk:
			if (Me->Job == Role::Cop) { return Self.Pick({"Say that again, and take your time. I'm writing it down.", "Tell me you're joking."}); }
			if (Me->Job == Role::Gangster) { return Self.Pick({"Now you're talking. But not out loud, and not here.", "Big talk. Come do some business, and then we'll see."}); }
			return Me->Personality.Honesty > 0.5f ? Self.Pick({"No. And you shouldn't either.", "I don't want any part of that."}) : Self.Pick({"I didn't hear that. And you didn't say it.", "You'd want to talk to somebody braver than me."});
		case Topic::Weather: return Self.Pick({"It'll turn. It always does up here.", "I've seen worse. I've seen April.", "You get used to it."});
		case Topic::Town:
			if (Me->Where == Place::Jail || Me->Where == Place::Prison) { return "It's got walls and a clock. What do you want me to say?"; }
			if (Me->Needs[static_cast<int>(Need::Safety)] > 0.6f) { return "It used to be quieter. I lock my door now."; }
			return Self.Pick({"It's small. Everybody knows what you did before you're done doing it.", "It grows on you. Like moss.", "I've thought about leaving. Then I think about packing."});
		case Topic::Age: return Me->Woman && Me->Age > 40 ? Self.Pick({"Old enough to know better than to answer that.", std::to_string(Me->Age) + ". And that stays between us."}) : std::to_string(Me->Age) + ". Why, how old do I look?";
		case Topic::Why:
			if (Recent && State.EventTurn >= State.Turns - 2) { return Recent->Actor == Nobody ? std::string("If I knew who it was, I might know why.") : Recent->Actor == SpeakerId ? std::string("You tell me. You did it.") : "You'd have to ask " + Self.Call(Recent->Actor) + " that."; }
			return Self.Pick({"That's just how it is.", "Do I need a reason?", "Long story."});
		case Topic::AboutMe: return Self.AboutSpeaker();
		case Topic::WhyCold: return Self.Grievance();
		case Topic::Trust:
			if (Said.bQuestion && SaysAny(Plain, {"trust you"})) { return Self.Pick({"You shouldn't, yet. We just met.", "You'll have to work that out yourself."}); }
			return bWarm ? Self.Pick({"I know I can.", "You've earned that much."}) : Self.Pick({"That's what people say right before I shouldn't.", "Trust takes a while. Keep showing up."});
		case Topic::MyName:
			NoteFact(World, NpcId, SpeakerId, "name", Said.Name);
			return Self.Pick({Said.Name + ". I'll remember that.", "Nice to meet you, " + Said.Name + "."});
		case Topic::SelfFact:
		{
			std::string Text = Line;
			while (!Text.empty() && (Text.back() == ' ' || Text.back() == '.' || Text.back() == '!')) { Text.pop_back(); }
			if (Asked == "name") { return Self.Pick({"Keep it to yourself, then.", "All right. No names."}); }
			const bool bPlans = Asked == "plans" || (Asked.empty() && StartsAny(Plain, {"i want", "i wanna", "im going to", "im gonna", "i plan", "im looking for", "im trying to"}));
			NoteFact(World, NpcId, SpeakerId, bPlans ? "plans" : Asked.empty() ? "said" : Asked, Text);
			if (Said.What != Deed::Count && Said.What >= Deed::Dealing) { return Me->Job == Role::Cop ? "You want to say that again, slowly?" : Self.Pick({"I'm going to pretend you didn't tell me that.", "Why would you tell me something like that?"}); }
			if (bPlans)
			{
				if (SaysAny(Plain, {"money", "rich", "cash", "fast"})) { return Self.Pick({"Careful. Fast money's never as fast as it looks.", "Everybody wants that. Most of them end up in the courthouse."}); }
				if (SaysAny(Plain, {"work", "job", "honest", "college", "school"})) { return Self.Pick({"Good. This town could use a few more like that.", "Honest work. Your parents must be relieved."}); }
				if (SaysAny(Plain, {"dont know", "no idea", "not sure", "nothing"})) { return Self.Pick({"Nobody does, at eighteen.", "You'll work it out. Most people do."}); }
				return Self.Pick({"Huh. Well, I hope it works out for you.", "I'd like to see that."});
			}
			const bool bSame = Plain.find(PlainWords(Me->Likes)) != std::string::npos || std::any_of(Me->Interests.begin(), Me->Interests.end(), [&](int Has) { return Plain.find(PlainWords(Interests()[static_cast<size_t>(Has)].Name)) != std::string::npos; });
			if (Asked == "fun") { return bSame ? "You too? I knew I liked you." : Self.Pick({"Never got into that, myself.", "Good. A person needs something."}); }
			if (SaysAny(Plain, {"tired", "sad", "lonely", "broke", "scared", "lost my", "sick", "alone"})) { return bWarm ? Self.Pick({"I'm sorry. Come by and talk if it gets bad.", "That's rough. You'll get through it."}) : Self.Pick({"Sorry to hear that.", "That's a hard one."}); }
			return Self.Pick({"Is that right?", "Good to know. I'll remember that.", "Huh. I wouldn't have guessed."});
		}
		case Topic::FindWork: return Self.WorkOnOffer();
		case Topic::Needs: return Self.AskFor();
		case Topic::Money: return Me->Needs[static_cast<int>(Need::Money)] > 0.6f ? "I'm short myself." : bWarm ? "I would if I could. Work for it, though, and we can talk." : "I don't lend money to people I just met.";
		case Topic::Food: return Me->Name == "Marcus Bell" ? "You're in the right place. Hot food's by the counter." : "The corner store on 5th Avenue does a decent meal, and it's cheap.";
		case Topic::Bed: return "There's a motel out on the edge of town, by the day. Or the apartment on 5th Avenue, if you've got a job and a deposit.";
		case Topic::Time:
		{
			const int HourOfDay = World.Hour() % 24, Shown = HourOfDay % 12 == 0 ? 12 : HourOfDay % 12;
			return "It's about " + std::to_string(Shown) + (HourOfDay < 12 ? " in the morning." : HourOfDay < 18 ? " in the afternoon." : " at night.");
		}
		case Topic::Drugs:
			if (Me->Job == Role::Cop) { return "You're asking a police officer that? Really?"; }
			if (Self.Human && Me->Sells >= 0 && Self.Human->Leads.count(NpcId)) { return "You know what I've got. Say when."; }
			return bWarm ? Self.Pick({"I might know somebody. Not here, not today.", "You're all right, but I don't know you that well yet."}) : Self.Pick({"I don't know what you're talking about.", "Wrong person. Don't ask me that."});
		case Topic::Secret:
			if (Self.Human && Self.Human->Secrets.count(NpcId)) { return "You already know mine. Keep it that way."; }
			return Self.View.Trust >= 40.f ? "There is something. Sit down with me properly and I'll tell you." : Self.Pick({"Everybody's got something. Mine's none of your business yet.", "If I did, I wouldn't say so on the street."});
		case Topic::Police:
			if (Me->Job == Role::Cop && OwnWords(Me->Name, Topic::Police).empty()) { return "You're looking at one. Is there a problem?"; }
			return Self.Own(Topic::Police, {"They come when you call. Eventually.", "I've got no quarrel with the police."});
		case Topic::Politics: return Self.Pick(World.PoliticsOf(NpcId));
		case Topic::Blame:
			bAskBack = false;
			if (!Said.bHostile) { return Self.Pick({"All right. Makes no difference to me.", "Everybody's got something they believe in."}); }
			return Self.Pick({"Stop there. The people who voted for this sit in Washington, and I can name them. It wasn't anybody's religion.", "No. My neighbors didn't start a war by praying somewhere I don't. Be angry at whoever signed it.", "That kind of talk isn't welcome here. I'm mad at a government, not at a people."});
		case Topic::Joke: return Self.Own(Topic::Joke, HasQuirk(*Me, Quirk::Joker) ? std::vector<std::string>{"I asked my boss for a raise. He handed me a ladder.", "My memory's perfect. It's just short.", "I used to be indecisive. Now I'm not so sure.", "My doctor told me to watch my drinking, so now I do it in front of a mirror."}
			: std::vector<std::string>{"You're looking at it.", "I'm not the funny one around here."});
		case Topic::Advice: return Self.Own(Topic::Advice, Self.Wisdom());
		default: break;
		}
		Out.bSure = false;
		if (Said.bQuestion) { return Self.Pick({"I couldn't tell you.", "That's not something I know about.", "You'd have to ask somebody else.", "No idea. Why do you ask?"}); }
		return Self.Pick({"Is that so?", "Hm. Go on.", "If you say so.", "I'm not sure what to say to that."});
	};
	Out.Say = Reply();
	// Nobody makes small talk right after being asked about a crime.
	for (const Topic Heavy : {Topic::Accused, Topic::CrimeTalk, Topic::Danger, Topic::Whodunit, Topic::Claim, Topic::Drugs, Topic::Secret, Topic::Sorry, Topic::WhyCold}) { bAskBack = bAskBack && Said.About != Heavy; }
	if (bAskBack) { Out.Say = Self.InTheirVoice(Out.Say) + Self.AskBack(); }
	if (State.ToldEvents.size() != Stories || Said.About == Topic::WhoSaid || Said.About == Topic::WhenWasIt || Said.About == Topic::AreYouSure) { State.EventTurn = State.Turns; }
	State.Last = Said.About;
	if (Said.Who != Nobody) { State.LastPerson = Said.Who; }
	++State.Turns;
	return Out;
}

std::vector<std::string> SuggestLines(const Sim& World, PersonId NpcId, PersonId SpeakerId, const TalkState& State)
{
	std::vector<std::string> Out;
	const Npc* Me = World.FindNpc(NpcId);
	const Player* Human = World.FindPlayer(SpeakerId);
	if (!Me || !Me->Alive || !Human) { return Out; }
	const auto Add = [&](const std::string& Line) { if (Out.size() < 5 && !State.Heard.count(PlainWords(Line)) && std::find(Out.begin(), Out.end(), Line) == Out.end()) { Out.push_back(Line); } };
	const Opinion View = World.OpinionOf(NpcId, SpeakerId);
	const Reaction Mood = World.ReactTo(NpcId, SpeakerId);
	const bool bWronged = std::any_of(Me->Memories.begin(), Me->Memories.end(), [&](const Memory& Known) { return Known.Actor == SpeakerId && Known.What >= Deed::Insult; });

	if (Mood != Reaction::Normal && Mood != Reaction::Friendly)
	{
		if (bWronged) { Add("I'm sorry about what I did."); }
		Add("What did I do to you?");
		Add("You can trust me.");
		Add("I'd better go. Bye.");
		return Out;
	}
	if (State.Asked == "plans") { Add("I'm looking for honest work."); Add("I want to make real money, fast."); Add("No idea yet."); }
	if (State.Asked == "fun") { Add("Fixing up old cars."); Add("Music, mostly."); Add("I like to keep to myself."); }
	if (State.Asked == "name") { Add("I'd rather not say."); }
	if (State.LastEvent && State.EventTurn == State.Turns - 1) { Add("Who told you that?"); Add("When was that?"); Add("What else have you heard?"); }
	if (State.LastPerson != Nobody && World.FindNpc(State.LastPerson)) { Add("Where can I find " + FirstOf(World.NameOf(State.LastPerson)) + "?"); }
	if (bWronged && View.Trust < 15.f) { Add("I'm sorry about what I did."); }
	Add("How are you doing?");
	Add("Heard any news?");
	if (World.Uprising().Stage == static_cast<int>(UnrestStage::Occupied)) { Add("What do you make of the soldiers?"); }
	else if (World.Uprising().Stage == static_cast<int>(UnrestStage::RevoltTalk)) { Add("Would you stand with the town?"); }
	else if (World.Uprising().Stage) { Add("What do you think about the war?"); }
	Add("Do you need anything?");
	if (Human->Employer < 0) { Add("Know anybody who's hiring?"); }
	Add("What do you do for a living?");
	if (State.Turns >= 2) { Add("What are you up to?"); }
	if (View.Trust >= OpenUpTrust) { Add("What's your story?"); }
	if (View.Trust >= 20.f && Me->Job != Role::Cop && Human->Leads.empty()) { Add("Know anybody who sells weed?"); }
	Add("What do you want out of life?");
	Add("What do you do for fun?");
	Add("Do you have family here?");
	Add("What do you think of me?");
	Add("Any advice?");
	return Out;
}
}
