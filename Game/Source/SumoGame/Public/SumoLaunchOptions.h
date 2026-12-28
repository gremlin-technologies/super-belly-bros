#pragma once

#include "CoreMinimal.h"

// What the game was started with:
//   --host [port]           wait for another copy, and play the left wrestler
//   --join address[:port]   join a waiting copy, and play the right wrestler
// For the automatic check of two copies:
//   --scripted              press buttons by script instead of reading the controls
//   --stop-at tick          write the match's hash at this tick to the log, then quit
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
	bool bScripted = false;
	uint32 StopAtTick = 0;

	static FSumoLaunchOptions Parse(const TCHAR* CommandLine);
};
