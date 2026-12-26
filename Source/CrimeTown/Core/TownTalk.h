// Turns an NPC's own knowledge into an AI prompt, and checks what the AI sends back.
#pragma once
#include "TownMind.h"

namespace Town
{
// What the online or local AI is told. Answer is what the NPC's own reasoning came up with, for the AI to put in its own words.
std::string BuildNpcPrompt(const Sim& World, PersonId NpcId, PersonId SpeakerId, const TalkResult* Answer = nullptr);

// Puts an AI's wording in place of the NPC's own answer, but only if it kept the facts and named nobody new.
// How the player's line came across is the AI's call only when the NPC's own reasoning had no idea what was said.
TalkResult UseWording(const Sim& World, PersonId NpcId, const TalkResult& Answer, const std::string& PlayerLine, const std::string& Say, const std::string& Tone);

// Applies the player's tone to the town. Unknown tones are ignored, so the AI cannot invent effects.
bool ApplyTone(Sim& World, PersonId NpcId, PersonId SpeakerId, const std::string& Tone, const std::vector<PersonId>& Witnesses);

std::string TrimForPrompt(const std::string& PlayerLine, size_t MaxLength = 300);

// Keeps spending under the player's own cap.
class SpendGuard
{
public:
	void Configure(double InputPricePerMillion, double OutputPricePerMillion, double Cap);
	bool CanAfford(int InputTokens, int MaxOutputTokens) const;
	void Reserve(int InputTokens, int MaxOutputTokens);
	void Settle(int ReservedInput, int ReservedOutput, int UsedInput, int UsedOutput);
	double Spent() const { return Total; }
	void SetSpent(double Amount) { Total = Amount; }

private:
	double Cost(int InputTokens, int OutputTokens) const;
	double InputPrice = 0.0;
	double OutputPrice = 0.0;
	double Limit = 0.0;
	double Total = 0.0;
	double Pending = 0.0;
};
}
