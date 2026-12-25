#include "StarterTown.h"

namespace Town
{
namespace
{
PersonId Add(Sim& World, const char* Name, Role Job, Place Where, Traits Personality, const char* Likes, const char* Dislikes, const char* Goal)
{
	Npc Person;
	Person.Name = Name;
	Person.Job = Job;
	Person.Where = Where;
	Person.Personality = Personality;
	Person.Likes = Likes;
	Person.Dislikes = Dislikes;
	Person.Goal = Goal;
	return World.AddNpc(Person);
}
}

void BuildStarterTown(Sim& World)
{
	// Traits: bravery, temper, loyalty, honesty
	const PersonId Marcus = Add(World, "Marcus Bell", Role::Clerk, Place::City, {0.35f, 0.4f, 0.7f, 0.8f}, "old soul records", "being rushed", "buy the store from the owner");
	const PersonId Dee = Add(World, "Dee Bell", Role::Civilian, Place::City, {0.8f, 0.75f, 0.95f, 0.6f}, "boxing", "bullies", "open a gym");
	Add(World, "Officer Ruiz", Role::Cop, Place::City, {0.8f, 0.4f, 0.6f, 0.9f}, "black coffee", "loose ends", "make detective");
	Add(World, "Officer Hanley", Role::Cop, Place::City, {0.6f, 0.7f, 0.3f, 0.2f}, "easy money", "paperwork", "retire early");
	const PersonId Priya = Add(World, "Priya Nair", Role::Civilian, Place::City, {0.5f, 0.2f, 0.6f, 0.9f}, "crosswords", "shouting", "finish nursing school");
	const PersonId Tomas = Add(World, "Tomas Vega", Role::Civilian, Place::City, {0.2f, 0.3f, 0.5f, 0.5f}, "pigeons", "guns", "pay off a debt");
	const PersonId Joy = Add(World, "Joy Okafor", Role::Civilian, Place::Motel, {0.6f, 0.5f, 0.6f, 0.4f}, "gossip", "cheap tippers", "take over the motel bar");
	const PersonId Sal = Add(World, "Sal Greco", Role::Gangster, Place::Motel, {0.75f, 0.6f, 0.7f, 0.2f}, "good shoes", "loud people", "run the whole block");
	const PersonId Nix = Add(World, "Nix", Role::Gangster, Place::City, {0.7f, 0.9f, 0.4f, 0.3f}, "fast cars", "being laughed at", "get out from under Sal");
	Add(World, "Walt Emmerich", Role::Civilian, Place::Motel, {0.4f, 0.3f, 0.4f, 0.7f}, "fishing", "change", "see the ocean once more");

	World.SetTie(Dee, Marcus, "sister", "brother");
	World.SetTie(Priya, Marcus, "friend", "friend");
	World.SetTie(Tomas, Joy, "cousin", "cousin");
	World.SetTie(Nix, Sal, "employee", "boss");
}
}
