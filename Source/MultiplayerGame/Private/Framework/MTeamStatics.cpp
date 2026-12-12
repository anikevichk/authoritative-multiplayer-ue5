#include "MTeamStatics.h"
#include "Misc/CommandLine.h"

uint8 UMTeamStatics::GetPlayerCountPerTeam() {
	/** Returns the team size: 5, or -PlayersPerTeam=N (1-50) for scalability tests. */
	static const uint8 Count = [] {
		int32 Value = DefaultPlayerCountPerTeam;
		FParse::Value(FCommandLine::Get(), TEXT("PlayersPerTeam="), Value);
		return static_cast<uint8>(FMath::Clamp(Value, 1, 50));
	}();
	return Count;
}
