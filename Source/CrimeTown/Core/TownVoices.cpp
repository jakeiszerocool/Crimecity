// What the ten people of the starter town say in their own words. Nothing here may give away a secret or a side business:
// the player can hear any of it from day one.
#include "TownMind.h"

namespace Town
{
namespace
{
struct OwnLine
{
	const char* Who;
	Topic About;
	const char* Person; // for Topic::Person, who they are talking about
	const char* Text;
};

const OwnLine OwnLines[] = {
	{"Marcus Bell", Topic::Feeling, "", "Oh, you know. Feet hurt, coffee's cold, nobody's robbed me yet today."},
	{"Marcus Bell", Topic::Work, "", "I run the register at the corner store. It was supposed to be one summer. That was eleven years ago."},
	{"Marcus Bell", Topic::Goal, "", "Don't laugh, but I want to buy this place. Put my own name on the lease."},
	{"Marcus Bell", Topic::Tastes, "", "Old soul records. You put on the right one after closing and the whole store feels different."},
	{"Marcus Bell", Topic::Advice, "", "Take your time. Everybody who comes in here in a hurry forgets something."},
	{"Marcus Bell", Topic::Joke, "", "A guy asked me if the milk was fresh. I said it was the last time I asked it."},
	{"Marcus Bell", Topic::Police, "", "They come in for coffee. One of them pays for it."},
	{"Marcus Bell", Topic::Person, "Dee Bell", "Dee's my little sister. I raised her, or she raised me, depends who you ask."},
	{"Marcus Bell", Topic::Person, "Nix", "Nix walks out of here with things he didn't pay for, and he smiles while he does it."},
	{"Marcus Bell", Topic::Person, "Priya Nair", "Priya's good people. Buys the same tea every morning and asks about my back."},
	{"Marcus Bell", Topic::Person, "Sal Greco", "Mr. Greco? He's always polite to me. I try to keep it that way."},

	{"Dee Bell", Topic::Feeling, "", "Still standing. That's a win in my book."},
	{"Dee Bell", Topic::Work, "", "I train people. Garage, heavy bag, whoever shows up. No sign on the door yet."},
	{"Dee Bell", Topic::Goal, "", "A gym. A real one, with a ring, where kids who get pushed around can learn to push back."},
	{"Dee Bell", Topic::Tastes, "", "Boxing. Watching it, teaching it, arguing about it."},
	{"Dee Bell", Topic::Advice, "", "Keep your hands up and your chin down. Works outside the ring too."},
	{"Dee Bell", Topic::Joke, "", "I don't do jokes. I do footwork."},
	{"Dee Bell", Topic::Police, "", "Ruiz is straight. Hanley I wouldn't trust to hold my coat."},
	{"Dee Bell", Topic::Person, "Marcus Bell", "Marcus is my brother. Softest man in town. You mess with him, you're in the ring with me."},
	{"Dee Bell", Topic::Person, "Officer Hanley", "Hanley picks on people who can't hit back. I know the type."},
	{"Dee Bell", Topic::Person, "Priya Nair", "She's patched up my knuckles more than once. Never asks for a dime."},
	{"Dee Bell", Topic::Person, "Nix", "All speed, no stance. One good jab and he'd fold."},

	{"Officer Ruiz", Topic::Feeling, "", "Long shift. Why, is there something I should know about?"},
	{"Officer Ruiz", Topic::Work, "", "Patrol. I drive around and ask people questions. Some of them even answer."},
	{"Officer Ruiz", Topic::Goal, "", "Detective. There are cases in this town somebody should have finished."},
	{"Officer Ruiz", Topic::Tastes, "", "Black coffee, and a report with no holes in it."},
	{"Officer Ruiz", Topic::Advice, "", "If you see something, write down the time. Everybody remembers what. Nobody remembers when."},
	{"Officer Ruiz", Topic::Joke, "", "Did you know a man once called us because his wallet was in his other pants? He wanted fingerprints."},
	{"Officer Ruiz", Topic::Person, "Officer Hanley", "What have you heard about Officer Hanley? No, go on. I'm listening."},
	{"Officer Ruiz", Topic::Person, "Sal Greco", "Mr. Greco has never been convicted of anything. Interesting, isn't it?"},
	{"Officer Ruiz", Topic::Person, "Joy Okafor", "Joy hears more in one night than I do in a month. Would she tell me? What do you think?"},

	{"Officer Hanley", Topic::Feeling, "", "My back hurts, my boat needs a motor, and I've still got six hours to go."},
	{"Officer Hanley", Topic::Work, "", "I protect and serve, pal. Mostly I sit in the car."},
	{"Officer Hanley", Topic::Goal, "", "Early retirement. Me, a boat, and nobody's paperwork."},
	{"Officer Hanley", Topic::Tastes, "", "Easy money. I mean, who doesn't?"},
	{"Officer Hanley", Topic::Advice, "", "Everything in this town has a price, pal. The trick is to ask nicely."},
	{"Officer Hanley", Topic::Joke, "", "What's the difference between me and a parking meter? The meter gives you time back."},
	{"Officer Hanley", Topic::Person, "Officer Ruiz", "Ruiz irons the uniform. Every day. You can't relax around somebody like that."},
	{"Officer Hanley", Topic::Person, "Sal Greco", "Sal? Businessman. Good tipper. That's all I ever noticed."},
	{"Officer Hanley", Topic::Person, "Dee Bell", "That one's got a mean right hand and a meaner opinion of me."},

	{"Priya Nair", Topic::Feeling, "", "Tired, but the good kind. Did you eat today? You look like you didn't eat."},
	{"Priya Nair", Topic::Work, "", "Mornings at the care home, and nursing school at night. Sleep is more of a hobby."},
	{"Priya Nair", Topic::Goal, "", "Finish nursing school. I failed one exam. Once. I'm over it. Mostly."},
	{"Priya Nair", Topic::Tastes, "", "Crosswords. In pen, before you ask."},
	{"Priya Nair", Topic::Advice, "", "Water, sleep, vegetables. Nobody ever listens, and then they come and find me."},
	{"Priya Nair", Topic::Joke, "", "Seven letters, 'hopeless case'. Patient. I thought it was funny."},
	{"Priya Nair", Topic::Police, "", "I just want everyone to get home in one piece. Them too."},
	{"Priya Nair", Topic::Person, "Marcus Bell", "Marcus is a friend. He should really have someone look at that back."},
	{"Priya Nair", Topic::Person, "Tomas Vega", "Tomas worries himself sick. I mean that medically."},
	{"Priya Nair", Topic::Person, "Walt Emmerich", "Walt tells me he feels fine. Walt has told me that with a fever."},

	{"Tomas Vega", Topic::Feeling, "", "Um. Fine. Sorry. Not really. But fine."},
	{"Tomas Vega", Topic::Work, "", "Odd jobs. Whatever pays this week. The pigeons don't pay, but they don't yell either."},
	{"Tomas Vega", Topic::Goal, "", "I owe some money. I'd like to not owe some money. That's the whole dream."},
	{"Tomas Vega", Topic::Tastes, "", "My pigeons. They always come back. Do you know how rare that is?"},
	{"Tomas Vega", Topic::Advice, "", "Don't borrow. Sorry. That's all I've got. Just don't borrow."},
	{"Tomas Vega", Topic::Joke, "", "I had one about a pigeon, but, um, it didn't land."},
	{"Tomas Vega", Topic::Police, "", "I don't talk to them. I don't talk about them. Sorry."},
	{"Tomas Vega", Topic::Person, "Joy Okafor", "Joy's my cousin. She got all the talking. I got the birds."},
	{"Tomas Vega", Topic::Person, "Nix", "Nix scares my birds. He does it on purpose. He laughs."},
	{"Tomas Vega", Topic::Person, "Sal Greco", "Please don't say his name so loud. Sorry. Just, please."},

	{"Joy Okafor", Topic::Feeling, "", "Honey, I'm upright and my hair's done. Everything else is a bonus."},
	{"Joy Okafor", Topic::Work, "", "I look after the motel bar. I pour, they talk. Best theater in the county."},
	{"Joy Okafor", Topic::Goal, "", "That bar's going to be mine one day. I already know where the stage goes."},
	{"Joy Okafor", Topic::Tastes, "", "Gossip, honey. A story for a story, that's my rate."},
	{"Joy Okafor", Topic::Advice, "", "Tip well and listen better, honey. You'd be amazed what falls out of people."},
	{"Joy Okafor", Topic::Joke, "", "A man walks into my bar and says he's only having one. That's the joke, honey."},
	{"Joy Okafor", Topic::Police, "", "They drink like everybody else, honey. Just with worse shoes."},
	{"Joy Okafor", Topic::Person, "Tomas Vega", "My cousin? Heart of gold, spine of pudding. I love him to death."},
	{"Joy Okafor", Topic::Person, "Walt Emmerich", "Walt's been on that same stool since before the stool. Never once told me the end of a story."},
	{"Joy Okafor", Topic::Person, "Sal Greco", "Sal tips in new bills and never raises his voice. You work out if that's good."},
	{"Joy Okafor", Topic::Person, "Marcus Bell", "Sweet boy. Somebody should take that man dancing."},

	{"Sal Greco", Topic::Feeling, "", "I am well. It is good of you to ask. Most people don't."},
	{"Sal Greco", Topic::Work, "", "I help people who need help. Then they help me. That is all a business is."},
	{"Sal Greco", Topic::Goal, "", "This block had many owners. I would like it to have one."},
	{"Sal Greco", Topic::Tastes, "", "Good shoes. I shined enough of them to know what I'm looking at."},
	{"Sal Greco", Topic::Advice, "", "Never raise your voice. If they can't hear you, they aren't afraid enough."},
	{"Sal Greco", Topic::Joke, "", "I don't tell jokes. People laugh anyway."},
	{"Sal Greco", Topic::Police, "", "Hard-working people. One of them, anyway."},
	{"Sal Greco", Topic::Person, "Nix", "Nix is young. He runs before he looks. But he is mine, so be polite."},
	{"Sal Greco", Topic::Person, "Tomas Vega", "Tomas and I have an arrangement. I'm very patient about it."},
	{"Sal Greco", Topic::Person, "Officer Ruiz", "An honest officer. It's a pity. They wear out so quickly."},

	{"Nix", Topic::Feeling, "", "Bored! You got anything? No? Then I'm still bored."},
	{"Nix", Topic::Work, "", "I run stuff around for Sal. This, that. Mostly that."},
	{"Nix", Topic::Goal, "", "I'm not doing this forever, okay? I've got plans. Fast ones."},
	{"Nix", Topic::Tastes, "", "Fast cars. Zero to gone. Bet you've never even done a hundred."},
	{"Nix", Topic::Advice, "", "Don't get caught. Boom. Best advice in town, no charge."},
	{"Nix", Topic::Joke, "", "You want a joke? Hanley chasing me on foot. Twice around the block, man."},
	{"Nix", Topic::Police, "", "Cops? Can't catch what they can't see, man."},
	{"Nix", Topic::Person, "Sal Greco", "Sal's the boss. That's it. That's all I'm saying about Sal."},
	{"Nix", Topic::Person, "Dee Bell", "She thinks she could take me. She couldn't. Probably. Don't tell her I said that."},
	{"Nix", Topic::Person, "Marcus Bell", "Store guy? He's fine. He should watch his shelves better, ha."},
	{"Nix", Topic::Person, "Walt Emmerich", "The old man? Drives like a grandma, but he knows every road out of here."},

	{"Walt Emmerich", Topic::Feeling, "", "Can't complain. Did once. Didn't help."},
	{"Walt Emmerich", Topic::Work, "", "Retired. Drove trucks thirty years. Now I sit, and I'm getting good at it."},
	{"Walt Emmerich", Topic::Goal, "", "I'd like to see the ocean once more. Fish are bigger there. So are the stories."},
	{"Walt Emmerich", Topic::Tastes, "", "Fishing. It's sitting still with an excuse."},
	{"Walt Emmerich", Topic::Advice, "", "Had a pike on the line once, big as a dog. Pulled too soon. That's the advice."},
	{"Walt Emmerich", Topic::Joke, "", "Fish walks into a bar. Dries out. Mm. That's about it."},
	{"Walt Emmerich", Topic::Police, "", "They do their job. I stay out of the way of it."},
	{"Walt Emmerich", Topic::Person, "Joy Okafor", "Joy keeps the glass full and asks too many questions. I come back for the first part."},
	{"Walt Emmerich", Topic::Person, "Nix", "Boy's in a hurry to get nowhere. I knew one like that."},
	{"Walt Emmerich", Topic::Person, "Priya Nair", "The nurse. Fusses over me. I let her. Don't tell her."},
};
}

std::string OwnWords(const std::string& Name, Topic About, const std::string& Person)
{
	for (const OwnLine& Line : OwnLines) { if (Line.About == About && Name == Line.Who && Person == Line.Person) { return Line.Text; } }
	return std::string();
}
}
