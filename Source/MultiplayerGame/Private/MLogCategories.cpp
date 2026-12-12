#include "MLogCategories.h"

DEFINE_LOG_CATEGORY(LogMGame);
DEFINE_LOG_CATEGORY(LogMLobby);
DEFINE_LOG_CATEGORY(LogMTeam);
DEFINE_LOG_CATEGORY(LogMCombat);
DEFINE_LOG_CATEGORY(LogMBot);
DEFINE_LOG_CATEGORY(LogMState);
DEFINE_LOG_CATEGORY(LogMPerf);

void LogStateValue(bool bOnServer, const FString& Key, int32 Value, bool bInitial) {
	/** Logs a state value set on the server or received by a client, with a timestamp for consistency.py. */
	UE_LOG(LogMState, Log, TEXT("%s State %s=%d t=%.4f%s"), bOnServer ? TEXT("[Server]") : TEXT("[Client]"),
		*Key, Value, FPlatformTime::Seconds(), bInitial ? TEXT(" initial") : TEXT(""));
}
