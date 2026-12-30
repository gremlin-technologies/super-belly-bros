#include "SumoLaunchOptions.h"

#include "Misc/Parse.h"
#include "UdpTransport.h"

#include "sumo/Sim.h"

FSumoLaunchOptions FSumoLaunchOptions::Parse(const TCHAR* CommandLine)
{
	TArray<FString> Words;
	FString Word;
	while (FParse::Token(CommandLine, Word, false))
	{
		Words.Add(Word);
	}

	FSumoLaunchOptions Options;
	for (int32 Index = 0; Index < Words.Num(); ++Index)
	{
		// The word after an option belongs to it, unless it's another option.
		const bool bHasValue = Words.IsValidIndex(Index + 1) && !Words[Index + 1].StartsWith(TEXT("-"));
		const FString Value = bHasValue ? Words[Index + 1] : FString();
		if (Words[Index] == TEXT("--host"))
		{
			Options.Link = ELink::Host;
			Options.HostPort = Value.IsNumeric() ? FCString::Atoi(*Value) : FUdpTransport::DefaultPort;
		}
		else if (Words[Index] == TEXT("--join"))
		{
			Options.Link = ELink::Join;
			Options.JoinAddress = bHasValue ? Value : TEXT("127.0.0.1");
		}
		else if (Words[Index] == TEXT("--tuning"))
		{
			Options.TuningFolder = Value;
		}
		else if (Words[Index] == TEXT("--scripted"))
		{
			Options.bScripted = true;
		}
		else if (Words[Index] == TEXT("--plain"))
		{
			Options.bPlain = true;
		}
		else if (Words[Index] == TEXT("--players") && Value.IsNumeric())
		{
			Options.Players = FMath::Clamp(FCString::Atoi(*Value), 2, static_cast<int32>(sumo::kMostPlayers));
		}
		else if (Words[Index] == TEXT("--arena"))
		{
			ESumoPlace Place = ESumoPlace::Hall;
			if (SumoPlace::FromId(Value, Place))
			{
				Options.Arena = Place;
			}
		}
		else if (Words[Index] == TEXT("--hold-keys"))
		{
			Value.ParseIntoArray(Options.HeldKeys, TEXT(","));
		}
		else if (Words[Index] == TEXT("--picture"))
		{
			Options.PictureFile = Value;
		}
		else if (Words[Index] == TEXT("--stop-at") && Value.IsNumeric())
		{
			Options.StopAtTick = static_cast<uint32>(FMath::Max(0, FCString::Atoi(*Value)));
		}
	}
	return Options;
}
