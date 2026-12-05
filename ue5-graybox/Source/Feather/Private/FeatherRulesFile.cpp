#include "FeatherRulesFile.h"

#include "Containers/StringConv.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool LoadFeatherRules(feather::Rules& OutRules, FString& OutError)
{
    const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Rules"), TEXT("Graybox.ini"));
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        OutError = FString::Printf(TEXT("Missing rules file: %s"), *Path);
        return false;
    }
    const FTCHARToUTF8 Utf8(*Text);
    std::string Error;
    const std::string_view Source(reinterpret_cast<const char*>(Utf8.Get()), Utf8.Length());
    if (!feather::readRules(Source, OutRules, Error))
    {
        OutError = FString::Printf(TEXT("Graybox.ini: %s"), UTF8_TO_TCHAR(Error.c_str()));
        return false;
    }
    return true;
}
