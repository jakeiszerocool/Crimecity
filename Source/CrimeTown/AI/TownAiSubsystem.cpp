#include "AI/TownAiSubsystem.h"
#include "AI/TownAiSettings.h"
#include "CrimeTown.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformMisc.h"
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
		Key.IsEmpty() ? TEXT("missing, using pre-written lines") : TEXT("found"), Guard.Spent(), Cap);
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

FString UTownAiSubsystem::BuildBody(const FString& SystemPrompt, const TArray<FTownChatLine>& History) const
{
	const UTownAiSettings* Settings = GetDefault<UTownAiSettings>();
	const bool bAnthropic = Settings->Service == ETownAiService::Anthropic;
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("model"), Settings->Model);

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
		Root->SetNumberField(Settings->OpenAiTokenField, Settings->MaxOutputTokens);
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

bool UTownAiSubsystem::ReadReply(const FString& Body, FTownAiReply& Reply, int32& InputTokens, int32& OutputTokens) const
{
	const bool bAnthropic = GetDefault<UTownAiSettings>()->Service == ETownAiService::Anthropic;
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
	const bool bLocal = IsLocal(Settings->Url);
	if (FDateTime::Now().ToString(TEXT("%Y-%m")) != Month) { LoadSpend(); }

	int32 Letters = SystemPrompt.Len();
	for (const FTownChatLine& Line : History) { Letters += Line.Text.Len(); }
	const int32 InputGuess = Letters / 3 + 300; // on the high side, so the cap is never overshot by much
	const int32 OutputGuess = Settings->MaxOutputTokens;

	const bool bSafeUrl = bLocal || Settings->Url.StartsWith(TEXT("https://")); // never send a key unencrypted
	if ((Key.IsEmpty() && !bLocal) || !bSafeUrl || InFlight >= Settings->MaxRequestsAtOnce || !Guard.CanAfford(InputGuess, OutputGuess))
	{
		Done(FTownAiReply());
		return;
	}

	const FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Settings->Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetTimeout(Settings->TimeoutSeconds);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (Settings->Service == ETownAiService::Anthropic)
	{
		Request->SetHeader(TEXT("x-api-key"), Key);
		Request->SetHeader(TEXT("anthropic-version"), TEXT("2023-06-01"));
	}
	else if (!Key.IsEmpty()) { Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Key); }
	Request->SetContentAsString(BuildBody(SystemPrompt, History));

	++InFlight;
	Guard.Reserve(InputGuess, OutputGuess);
	Request->OnProcessRequestComplete().BindWeakLambda(this,
		[this, InputGuess, OutputGuess, Done = MoveTemp(Done)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		--InFlight;
		FTownAiReply Reply;
		// No answer at all may still have been billed, so count the full guess.
		int32 InputUsed = InputGuess, OutputUsed = OutputGuess;
		if (bConnected && Response.IsValid())
		{
			if (Response->GetResponseCode() == 200) { ReadReply(Response->GetContentAsString(), Reply, InputUsed, OutputUsed); }
			else
			{
				InputUsed = OutputUsed = 0;
				UE_LOG(LogCrimeTown, Warning, TEXT("Town AI answered %d: %s"), Response->GetResponseCode(), *Response->GetContentAsString().Left(300));
			}
		}
		Guard.Settle(InputGuess, OutputGuess, InputUsed, OutputUsed);
		SaveSpend();
		Done(Reply);
	});
	Request->ProcessRequest();
}
