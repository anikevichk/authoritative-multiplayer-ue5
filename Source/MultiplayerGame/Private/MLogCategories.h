#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogMGame, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMLobby, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMTeam, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMCombat, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMBot, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMState, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogMPerf, Log, All);

void LogStateValue(bool bOnServer, const FString& Key, int32 Value, bool bInitial = false);
