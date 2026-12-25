#pragma once
#include "CoreMinimal.h"
#include <string>

DECLARE_LOG_CATEGORY_EXTERN(LogCrimeTown, Log, All);

// The brain uses std::string (UTF-8); Unreal uses FString.
inline FString ToUnreal(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
inline std::string FromUnreal(const FString& Text) { return std::string(TCHAR_TO_UTF8(*Text)); }
