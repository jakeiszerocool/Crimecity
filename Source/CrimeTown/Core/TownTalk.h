// Turns an NPC's own knowledge into an AI prompt, and checks what the AI sends back.
#pragma once
#include "TownSim.h"

namespace Town
{
// What the AI (or the offline fallback) decided the NPC does with one line of dialogue.
struct TalkResult
{
	std::string Say;
	std::string PlayerTone = "neutral"; // kind, neutral, insult, threat
};

std::string BuildNpcPrompt(const Sim& World, PersonId NpcId, PersonId SpeakerId);
TalkResult FallbackTalk(const Sim& World, PersonId NpcId, PersonId SpeakerId, const std::string& PlayerLine);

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
