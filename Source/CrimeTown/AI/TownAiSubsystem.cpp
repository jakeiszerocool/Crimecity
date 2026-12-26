#include "AI/TownAiSubsystem.h"
#include "AI/TownAiSettings.h"
#include "CrimeTown.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
FString AiFile(const TCHAR* Name) { return FPaths::ProjectSavedDir() / TEXT("AI") / Name; }

// The shape every reply must have: what to say, and how the player's line came across.
TSharedRef<FJsonObject> ReplySchema()
{
	TArray<TSharedPtr<FJsonValue>> Tones;
	for (const TCHAR* Tone : {TEXT("kind"), TEXT("neutral"), TEXT("insult"), TEXT("threat")}) { Tones.Add(MakeShared<FJsonValueString>(Tone)); }
	const TSharedRef<FJsonObject> Say = MakeShared<FJsonObject>();
	Say->SetStringField(TEXT("type"), TEXT("string"));
	const TSharedRef<FJsonObject> ToneField = MakeShared<FJsonObject>();
	ToneField->SetStringField(TEXT("type"), TEXT("string"));
	ToneField->SetArrayField(TEXT("enum"), Tones);
	const TSharedRef<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetObjectField(TEXT("tone"), ToneField);
	Fields->SetObjectField(TEXT("say"), Say);
	const TSharedRef<FJsonObject> Schema = MakeShared<FJsonObject>();
	Schema->SetStringField(TEXT("type"), TEXT("object"));
	Schema->SetObjectField(TEXT("properties"), Fields);
	TArray<TSharedPtr<FJsonValue>> Required;
	Required.Add(MakeShared<FJsonValueString>(TEXT("tone")));
	Required.Add(MakeShared<FJsonValueString>(TEXT("say")));
	Schema->SetArrayField(TEXT("required"), Required);
	Schema->SetBoolField(TEXT("additionalProperties"), false);
	return Schema;
}

TSharedPtr<FJsonValue> Message(const TCHAR* Role, const FString& Text)
{
	const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	Out->SetStringField(TEXT("role"), Role);
	Out->SetStringField(TEXT("content"), Text);
	return MakeShared<FJsonValueObject>(Out);
}

TSharedPtr<FJsonObject> ParseJson(const FString& Text)
{
	TSharedPtr<FJsonObject> Out;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	return FJsonSerializer::Deserialize(Reader, Out) ? Out : nullptr;
}

bool IsLocal(const FString& Url) { return Url.StartsWith(TEXT("http://127.0.0.1:")) || Url.StartsWith(TEXT("http://localhost:")); }
}

void UTownAiSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();

	// Each player brings their own key. It stays on this PC and out of the game files.
	Key = FPlatformMisc::GetEnvironmentVariable(TEXT("CRIMETOWN_AI_KEY"));
	if (Key.IsEmpty()) { FFileHelper::LoadFileToString(Key, *AiFile(TEXT("key.txt"))); }
	Key.TrimStartAndEndInline();

	double Cap = Settings->DefaultMonthlyCap;
	FString CapText;
	if (FFileHelper::LoadFileToString(CapText, *AiFile(TEXT("monthly_cap.txt")))) { Cap = FCString::Atod(*CapText); }
	Guard.Configure(Settings->InputPricePerMillion, Settings->OutputPricePerMillion, Cap);
	LoadSpend();
	UE_LOG(LogCrimeTown, Log, TEXT("Town AI: %s, key %s, $%.4f of $%.2f used this month"), *Settings->Model,
		Key.IsEmpty() ? TEXT("missing") : TEXT("found"), Guard.Spent(), Cap);
	LookForLocalAi();
}

// Asks the server on this PC which model it has loaded. Loading one can take a minute, so the game never causes that itself.
void UTownAiSubsystem::LookForLocalAi()
{
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();
	const double Now = FPlatformTime::Seconds();
	if (bLooking || Now < NextLook || !Key.IsEmpty() || !IsLocal(Settings->LocalUrl)) { return; }
	bLooking = true;
	NextLook = Now + 30.0;
	const FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Settings->LocalUrl / TEXT("api/v0/models"));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(3.f);
	Request->OnProcessRequestComplete().BindWeakLambda(this, [this](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		bLooking = false;
		const FString Before = FoundModel;
		FoundModel.Empty();
		const FString Wanted = GetDefault<UTownAiSettings>()->LocalModel;
		const TSharedPtr<FJsonObject> Root = bConnected && Response.IsValid() && Response->GetResponseCode() == 200 ? ParseJson(Response->GetContentAsString()) : nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Models = nullptr;
		if (Root.IsValid() && Root->TryGetArrayField(TEXT("data"), Models))
		{
			// LM Studio also lists small helper models of its own as loaded, so take the one with the most room for a conversation.
			double Most = 0.0;
			for (const TSharedPtr<FJsonValue>& Entry : *Models)
			{
				const TSharedPtr<FJsonObject>* Item = nullptr;
				FString Name, Kind, State;
				if (!Entry.IsValid() || !Entry->TryGetObject(Item) || !(*Item)->TryGetStringField(TEXT("id"), Name)) { continue; }
				(*Item)->TryGetStringField(TEXT("type"), Kind);
				(*Item)->TryGetStringField(TEXT("state"), State);
				if (State != TEXT("loaded") || (Kind != TEXT("llm") && Kind != TEXT("vlm"))) { continue; }
				if (Wanted == Name) { FoundModel = Name; break; }
				double Room = 4096.0;
				(*Item)->TryGetNumberField(TEXT("loaded_context_length"), Room);
				if (Wanted.IsEmpty() && Room >= 4096.0 && Room > Most) { FoundModel = Name; Most = Room; }
			}
		}
		if (FoundModel != Before) { UE_LOG(LogCrimeTown, Log, TEXT("Town AI on this PC: %s"), FoundModel.IsEmpty() ? TEXT("gone") : *FoundModel); }
	});
	Request->ProcessRequest();
}

bool UTownAiSubsystem::FindRoute(FTownAiRoute& Out)
{
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();
	Out.bLocal = IsLocal(Settings->Url);
	if (!Key.IsEmpty() || Out.bLocal)
	{
		Out.bAnthropic = Settings->Service == ETownAiService::Anthropic;
		Out.Url = Settings->Url;
		Out.Model = Settings->Model;
		return Out.bLocal || Settings->Url.StartsWith(TEXT("https://")); // never send a key unencrypted
	}
	LookForLocalAi(); // for next time: it may have been started or closed since
	if (FoundModel.IsEmpty()) { return false; }
	Out.bLocal = true;
	Out.Url = Settings->LocalUrl / TEXT("v1/chat/completions");
	Out.Model = FoundModel;
	return true;
}

void UTownAiSubsystem::LoadSpend()
{
	Month = FDateTime::Now().ToString(TEXT("%Y-%m"));
	Guard.SetSpent(0.0);
	FString Text, SavedMonth, Amount;
	if (FFileHelper::LoadFileToString(Text, *AiFile(TEXT("spend.txt"))) && Text.Split(TEXT(" "), &SavedMonth, &Amount) && SavedMonth == Month)
	{
		Guard.SetSpent(FCString::Atod(*Amount));
	}
}

void UTownAiSubsystem::SaveSpend() const
{
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s %.8f"), *Month, Guard.Spent()), *AiFile(TEXT("spend.txt")));
}

FString UTownAiSubsystem::BuildBody(const FTownAiRoute& Route, const FString& SystemPrompt, const TArray<FTownChatLine>& History) const
{
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();
	const bool bAnthropic = Route.bAnthropic;
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("model"), Route.Model);

	TArray<TSharedPtr<FJsonValue>> Messages;
	if (!bAnthropic) { Messages.Add(Message(TEXT("system"), SystemPrompt)); }
	for (const FTownChatLine& Line : History) { Messages.Add(Message(Line.bFromPlayer ? TEXT("user") : TEXT("assistant"), Line.Text)); }
	Root->SetArrayField(TEXT("messages"), Messages);

	const TSharedRef<FJsonObject> Format = MakeShared<FJsonObject>();
	Format->SetStringField(TEXT("type"), TEXT("json_schema"));
	if (bAnthropic)
	{
		Root->SetStringField(TEXT("system"), SystemPrompt);
		Root->SetNumberField(TEXT("max_tokens"), Settings->MaxOutputTokens);
		const TSharedRef<FJsonObject> Thinking = MakeShared<FJsonObject>();
		Thinking->SetStringField(TEXT("type"), TEXT("disabled")); // quick replies matter more here
		Root->SetObjectField(TEXT("thinking"), Thinking);
		Format->SetObjectField(TEXT("schema"), ReplySchema());
		const TSharedRef<FJsonObject> Output = MakeShared<FJsonObject>();
		Output->SetObjectField(TEXT("format"), Format);
		Root->SetObjectField(TEXT("output_config"), Output);
	}
	else
	{
		Root->SetNumberField(Route.bLocal ? FString(TEXT("max_tokens")) : Settings->OpenAiTokenField, Settings->MaxOutputTokens);
		if (Route.bLocal) { Root->SetNumberField(TEXT("temperature"), 0.7); } // small models drift from the facts when it is higher
		const TSharedRef<FJsonObject> Named = MakeShared<FJsonObject>();
		Named->SetStringField(TEXT("name"), TEXT("npc_reply"));
		Named->SetBoolField(TEXT("strict"), true);
		Named->SetObjectField(TEXT("schema"), ReplySchema());
		Format->SetObjectField(TEXT("json_schema"), Named);
		Root->SetObjectField(TEXT("response_format"), Format);
	}

	FString Out;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(Root, Writer);
	return Out;
}

bool UTownAiSubsystem::ReadReply(const FTownAiRoute& Route, const FString& Body, FTownAiReply& Reply, int32& InputTokens, int32& OutputTokens) const
{
	const bool bAnthropic = Route.bAnthropic;
	const TSharedPtr<FJsonObject> Root = ParseJson(Body);
	if (!Root.IsValid()) { return false; }

	const TSharedPtr<FJsonObject>* Usage = nullptr;
	if (Root->TryGetObjectField(TEXT("usage"), Usage))
	{
		(*Usage)->TryGetNumberField(bAnthropic ? TEXT("input_tokens") : TEXT("prompt_tokens"), InputTokens);
		(*Usage)->TryGetNumberField(bAnthropic ? TEXT("output_tokens") : TEXT("completion_tokens"), OutputTokens);
	}

	FString Text;
	const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
	if (Root->TryGetArrayField(bAnthropic ? TEXT("content") : TEXT("choices"), Parts))
	{
		for (const TSharedPtr<FJsonValue>& Part : *Parts)
		{
			const TSharedPtr<FJsonObject>* Item = nullptr;
			if (!Part.IsValid() || !Part->TryGetObject(Item)) { continue; }
			const TSharedPtr<FJsonObject>* Inner = nullptr;
			if (bAnthropic ? (*Item)->TryGetStringField(TEXT("text"), Text)
				: ((*Item)->TryGetObjectField(TEXT("message"), Inner) && (*Inner)->TryGetStringField(TEXT("content"), Text)))
			{
				break;
			}
		}
	}
	const TSharedPtr<FJsonObject> Answer = ParseJson(Text);
	Reply.bOk = Answer.IsValid() && Answer->TryGetStringField(TEXT("say"), Reply.Say) && Answer->TryGetStringField(TEXT("tone"), Reply.Tone) && !Reply.Say.IsEmpty();
	Reply.Say.LeftInline(400);
	return Reply.bOk;
}

void UTownAiSubsystem::Ask(const FString& SystemPrompt, const TArray<FTownChatLine>& History, TFunction<void(const FTownAiReply&)> Done)
{
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();
	FTownAiRoute Route;
	const bool bRoute = FindRoute(Route);
	if (FDateTime::Now().ToString(TEXT("%Y-%m")) != Month) { LoadSpend(); }

	int32 Letters = SystemPrompt.Len();
	for (const FTownChatLine& Line : History) { Letters += Line.Text.Len(); }
	const int32 InputGuess = Letters / 3 + 300; // on the high side, so the cap is never overshot by much
	const int32 OutputGuess = Settings->MaxOutputTokens;

	if (!bRoute || InFlight >= Settings->MaxRequestsAtOnce || (!Route.bLocal && !Guard.CanAfford(InputGuess, OutputGuess)))
	{
		Done(FTownAiReply());
		return;
	}

	const FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Route.Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetTimeout(Route.bLocal ? Settings->LocalTimeoutSeconds : Settings->TimeoutSeconds);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (Route.bAnthropic)
	{
		Request->SetHeader(TEXT("x-api-key"), Key);
		Request->SetHeader(TEXT("anthropic-version"), TEXT("2023-06-01"));
	}
	else if (!Key.IsEmpty()) { Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Key); }
	Request->SetContentAsString(BuildBody(Route, SystemPrompt, History));

	++InFlight;
	if (!Route.bLocal) { Guard.Reserve(InputGuess, OutputGuess); }
	Request->OnProcessRequestComplete().BindWeakLambda(this,
		[this, Route, InputGuess, OutputGuess, Done = MoveTemp(Done)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		--InFlight;
		FTownAiReply Reply;
		// No answer at all may still have been billed, so count the full guess.
		int32 InputUsed = InputGuess, OutputUsed = OutputGuess;
		if (bConnected && Response.IsValid())
		{
			if (Response->GetResponseCode() == 200) { ReadReply(Route, Response->GetContentAsString(), Reply, InputUsed, OutputUsed); }
			else
			{
				InputUsed = OutputUsed = 0;
				UE_LOG(LogCrimeTown, Warning, TEXT("Town AI answered %d: %s"), Response->GetResponseCode(), *Response->GetContentAsString().Left(300));
			}
		}
		if (!Route.bLocal)
		{
			Guard.Settle(InputGuess, OutputGuess, InputUsed, OutputUsed);
			SaveSpend();
		}
		else if (!Reply.bOk) { NextLook = 0.0; LookForLocalAi(); } // it may have been closed
		Done(Reply);
	});
	Request->ProcessRequest();
}
