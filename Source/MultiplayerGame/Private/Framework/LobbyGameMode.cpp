// Fill out your copyright notice in the Description page of Project Settings.


#include "Framework/LobbyGameMode.h"
#include "Framework/MGameState.h"
#include "MLogCategories.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

ALobbyGameMode::ALobbyGameMode() {
	/** Enables seamless travel and turns off the match rules for the lobby. */
	bUseSeamlessTravel = true;
	bMatchRulesEnabled = false;
}

void ALobbyGameMode::BeginPlay() {
	/** Reads -ExpectedPlayers= and starts the timer that checks the lobby once per second. */
	Super::BeginPlay();

	if (ParseExpectedPlayerCount(FCommandLine::Get(), ExpectedPlayerCount)) {
		UE_LOG(LogMLobby, Log, TEXT("[Server] Waiting for %d players before the start"), ExpectedPlayerCount);
	}
	GetWorldTimerManager().SetTimer(StartCountdownTimer, this, &ALobbyGameMode::UpdateStartCountdown, 1.f, true);
}

void ALobbyGameMode::Logout(AController* Exiting) {
	/** Frees the slot of a player who disconnected. */
	const APlayerState* LeavingPlayer = Exiting ? Exiting->PlayerState : nullptr;
	UE_LOG(LogMLobby, Log, TEXT("[Server] %s left the lobby"),
		LeavingPlayer ? *LeavingPlayer->GetPlayerName() : TEXT("unknown player"));

	if (AMGameState* MGameState = GetGameState<AMGameState>()) {
		MGameState->RemovePlayerSelection(LeavingPlayer);
	}
	Super::Logout(Exiting);
}

void ALobbyGameMode::UpdateStartCountdown() {
	/** Advances or resets the start countdown and travels to the game map when it ends. */
	AMGameState* MGameState = GetGameState<AMGameState>();
	if (!MGameState) return;

	const int32 Countdown = MGameState->GetStartCountdown();
	const int32 NextCountdown = GetNextStartCountdown(
		AreStartConditionsMet(MGameState), Countdown, StartCountdownDuration);
	if (NextCountdown < 0 && Countdown >= 0)
		UE_LOG(LogMLobby, Log, TEXT("[Server] Countdown cancelled, start conditions are no longer met"));
	if (NextCountdown >= 0 && Countdown < 0)
		UE_LOG(LogMLobby, Log, TEXT("[Server] All players are ready, match starts in %d s"), NextCountdown);
	MGameState->SetStartCountdown(NextCountdown);
	if (NextCountdown != 0) return;

	GetWorldTimerManager().ClearTimer(StartCountdownTimer);
	UE_LOG(LogMLobby, Log, TEXT("[Server] Travelling to %s"), *GameMapPath);
	GetWorld()->ServerTravel(GameMapPath);
}

bool ALobbyGameMode::AreStartConditionsMet(const AMGameState* MGameState) const {
	/** Returns true when all expected players have joined, every player holds a slot and both teams have players. */
	return MGameState->PlayerArray.Num() >= ExpectedPlayerCount && MGameState->CanStart();
}

bool ALobbyGameMode::ParseExpectedPlayerCount(const TCHAR* CommandLine, int32& OutCount) {
	/** Reads -ExpectedPlayers=N; returns false when the argument is missing. */
	return FParse::Value(CommandLine, TEXT("ExpectedPlayers="), OutCount);
}

int32 ALobbyGameMode::GetNextStartCountdown(bool bStartConditionsMet, int32 Countdown, int32 Duration) {
	/** Returns the next countdown value: -1 if not ready, then the full duration down to 0 (travel). */
	if (!bStartConditionsMet) return -1;
	if (Countdown < 0) return Duration;
	return FMath::Max(Countdown - 1, 0);
}
