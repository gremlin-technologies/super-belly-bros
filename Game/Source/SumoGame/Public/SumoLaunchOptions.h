#pragma once

#include "CoreMinimal.h"
#include "SumoPlace.h"

// What the game was started with:
//   --host [port]           wait for another copy, and play the left wrestler
//   --join address[:port]   join a waiting copy, and play the right wrestler
//   --tuning folder         read the feel values from here (see /Tuning)
// For the automatic check of two copies:
//   --scripted              press buttons by script instead of reading the controls
//   --stop-at tick          write the match's hash at this tick to the log, then quit
//   --players 4             with --scripted, how many wrestle
// For the automatic check of the controls, with --stop-at:
//   --hold-keys D,Left      hold these keys down, as if someone pressed them
// To compare:
//   --plain                 nothing from Art/, only Unreal's own shapes
//   --arena Cookie          play here, whatever was picked: Hall or Cookie
// For pictures, on a machine with a graphics card:
//   --picture /path/file.png   save what's on the screen after one second, then quit
struct SUMOGAME_API FSumoLaunchOptions
{
	enum class ELink : uint8
	{
		None,
		Host,
		Join,
	};

	ELink Link = ELink::None;
	int32 HostPort = 0;
	FString JoinAddress;
	FString TuningFolder;
	bool bScripted = false;
	int32 Players = 2;
	uint32 StopAtTick = 0;
	FString PictureFile;
	bool bPlain = false;
	TOptional<ESumoPlace> Arena;
	TArray<FString> HeldKeys;

	static FSumoLaunchOptions Parse(const TCHAR* CommandLine);
};
