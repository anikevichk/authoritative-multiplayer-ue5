// Fill out your copyright notice in the Description page of Project Settings.


#include "Framework/MGameMode.h"
#include "MLogCategories.h"
#include "Character/MCharacter.h"
#include "EngineUtils.h"
#include "Framework/MGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerStart.h"
#include "Framework/MTeamStatics.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Player/MPlayerController.h"
#include "Player/MPlayerState.h"
#include "TimerManager.h"
#include "Engine/NetDriver.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"

void FMFrameStats::Add(double FrameSeconds, double IdleSeconds) {
	/** Adds one server frame: its full length and the busy part without the idle wait. */
	const double Busy = FMath::Max(0.0, FrameSeconds - IdleSeconds);
	++Frames;
	FrameSum += FrameSeconds;
	FrameMax = FMath::Max(FrameMax, FrameSeconds);
	BusySum += Busy;
	BusyMax = FMath::Max(BusyMax, Busy);
}

double FMFrameStats::GetFrameMeanMs() const {
	/** Returns the mean frame length in milliseconds, 0 without frames. */
	return Frames ? FrameSum / Frames * 1000.0 : 0.0;
}

double FMFrameStats::GetBusyMeanMs() const {
	/** Returns the mean working time of a frame in milliseconds, 0 without frames. */
	return Frames ? BusySum / Frames * 1000.0 : 0.0;
}

AMGameMode::AMGameMode() {
	/** Enables ticking, used only to collect the frame times of the dedicated server for the performance log. */
	PrimaryActorTick.bCanEverTick = true;
}

void AMGameMode::Tick(float DeltaSeconds) {
	/** Collects the length and the working time of every server frame during the match. */
	Super::Tick(DeltaSeconds);
	if (PerformanceTimer.IsValid()) FrameStats.Add(FApp::GetDeltaTime(), FApp::GetIdleTime());
}

void AMGameMode::LogPerformance() {
	/** Logs the server load of the last interval (frame time, CPU, memory, clients, traffic) for perf.py. */
	const UNetDriver* NetDriver = GetWorld()->GetNetDriver();
	const FCPUTime CPUTime = FPlatformTime::GetCPUTime();
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = LastPerformanceLogTime > 0.0 ? Now - LastPerformanceLogTime : PerformanceLogInterval;
	const uint32 InTotalBytes = NetDriver ? NetDriver->InTotalBytes : 0u;
	const uint32 OutTotalBytes = NetDriver ? NetDriver->OutTotalBytes : 0u;
	UE_LOG(LogMPerf, Log,
		TEXT("[Server] Perf frame_ms=%.2f frame_max_ms=%.2f busy_ms=%.2f busy_max_ms=%.2f cpu=%.1f mem_mb=%.0f "
			 "clients=%d in_bps=%.0f out_bps=%.0f"),
		FrameStats.GetFrameMeanMs(), FrameStats.FrameMax * 1000.0, FrameStats.GetBusyMeanMs(),
		FrameStats.BusyMax * 1000.0, CPUTime.CPUTimePctRelative,
		FPlatformMemory::GetStats().UsedPhysical / (1024.0 * 1024.0),
		NetDriver ? NetDriver->ClientConnections.Num() : 0, (InTotalBytes - LastInTotalBytes) / Elapsed,
		(OutTotalBytes - LastOutTotalBytes) / Elapsed);
	FrameStats = FMFrameStats();
	LastInTotalBytes = InTotalBytes;
	LastOutTotalBytes = OutTotalBytes;
	LastPerformanceLogTime = Now;
}

void AMGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) {
	/** Raises the engine player limit to the slot count, so every slot can be taken. */
	Super::InitGame(MapName, Options, ErrorMessage);
	if (GameSession)
		GameSession->MaxPlayers = FMath::Max(
			GameSession->MaxPlayers, static_cast<int32>(UMTeamStatics::GetSlotCount()));
}

void AMGameMode::BeginPlay() {
	/** Starts the match time limit on the game map; the lobby turns the match rules off. */
	Super::BeginPlay();
	if (!bMatchRulesEnabled) return;

	if (ParseScoreToWin(FCommandLine::Get(), ScoreToWin)) {
		UE_LOG(LogMGame, Log, TEXT("[Server] Kill limit set to %d by the command line"), ScoreToWin);
	}
	if (AMGameState* MGameState = GetMGameState()) MGameState->StartMatch(MatchDuration);
	GetWorldTimerManager().SetTimer(MatchTimer, this, &AMGameMode::OnMatchTimeUp, MatchDuration, false);
	UE_LOG(LogMGame, Log, TEXT("[Server] Match started: %d kills to win, time limit %.0fs"), ScoreToWin, MatchDuration);
	if (GetNetMode() == NM_DedicatedServer) {
		GetWorldTimerManager().SetTimer(
			PerformanceTimer, this, &AMGameMode::LogPerformance, PerformanceLogInterval, true);
	}
}

FString AMGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId,
	const FString& Options, const FString& Portal) {
	/** Marks the player as a bot when the client connected with the ?Bot URL option. */
	if (NewPlayerController && NewPlayerController->PlayerState) {
		NewPlayerController->PlayerState->SetIsABot(IsBotConnection(Options));
	}
	return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
}

bool AMGameMode::ParseScoreToWin(const TCHAR* CommandLine, int32& OutScore) {
	/** Reads -ScoreToWin=N; returns false when the argument is missing or not positive. */
	int32 Score = 0;
	if (!FParse::Value(CommandLine, TEXT("ScoreToWin="), Score) || Score <= 0) return false;
	OutScore = Score;
	return true;
}

bool AMGameMode::IsBotConnection(const FString& Options) {
	/** Returns true when the connection URL options contain the ?Bot option sent by a bot client. */
	return UGameplayStatics::HasOption(Options, TEXT("Bot"));
}

void AMGameMode::PostLogin(APlayerController* NewPlayer) {
	/** Names players Player1, Player2, ... and bots Bot1, Bot2, ... in the order they joined. */
	Super::PostLogin(NewPlayer);

	const FString PlayerName = MakePlayerName(NewPlayer->PlayerState && NewPlayer->PlayerState->IsABot());
	ChangeName(NewPlayer, PlayerName, false);
	UE_LOG(LogMGame, Log, TEXT("[Server] %s joined"), *PlayerName);
}

FString AMGameMode::MakePlayerName(bool bIsBot) {
	/** Returns the next name in the join order, Player1, Player2, ... for players and Bot1, Bot2, ... for bots. */
	return bIsBot ? FString::Printf(TEXT("Bot%d"), ++JoinedBotCount)
		: FString::Printf(TEXT("Player%d"), ++JoinedPlayerCount);
}

AActor* AMGameMode::ChoosePlayerStart_Implementation(AController* Player) {
	/** Picks the team's player start farthest from living characters; untagged starts are a fallback. */
	const AMPlayerState* MPlayerState = Player ? Player->GetPlayerState<AMPlayerState>() : nullptr;
	const FName TeamTag = MPlayerState && MPlayerState->GetTeamID() != FGenericTeamId::NoTeam
		? FName(FString::Printf(TEXT("Team%d"), MPlayerState->GetTeamID().GetId()))
		: NAME_None;

	TArray<APlayerStart*> Candidates;
	for (APlayerStart* PlayerStart : TActorRange<APlayerStart>(GetWorld())) {
		if (PlayerStart->PlayerStartTag == TeamTag) Candidates.Add(PlayerStart);
	}
	if (Candidates.IsEmpty()) {
		for (APlayerStart* PlayerStart : TActorRange<APlayerStart>(GetWorld())) Candidates.Add(PlayerStart);
	}

	AActor* BestStart = nullptr;
	float BestDistanceSquared = -1.f;

	for (APlayerStart* PlayerStart : Candidates) {
		float NearestDistanceSquared = TNumericLimits<float>::Max();
		for (const AMCharacter* Character : TActorRange<AMCharacter>(GetWorld())) {
			if (Character->IsDead()) continue;
			NearestDistanceSquared = FMath::Min(NearestDistanceSquared,
				FVector::DistSquared(Character->GetActorLocation(), PlayerStart->GetActorLocation()));
		}
		if (NearestDistanceSquared > BestDistanceSquared) {
			BestDistanceSquared = NearestDistanceSquared;
			BestStart = PlayerStart;
		}
	}
	return BestStart ? BestStart : Super::ChoosePlayerStart_Implementation(Player);
}

bool AMGameMode::ShouldSpawnAtStartSpot(AController* Player) {
	/** Always picks a new player start; the engine would reuse the first one on every respawn. */
	return false;
}

void AMGameMode::CharacterKilled(AMCharacter* Victim, AController* Killer) {
	/** Handles a kill: scores the point and schedules the victim's respawn unless the match ended. */
	const AMGameState* MGameState = GetMGameState();
	if (!Victim || !MGameState || MGameState->IsMatchOver()) return;

	if (AwardKill(Killer)) return;

	const FString KillerName = Killer && Killer->PlayerState ? Killer->PlayerState->GetPlayerName() : FString();
	ScheduleRespawn(Victim->GetController<AMPlayerController>(), KillerName);
}

bool AMGameMode::AwardKill(AController* Killer) {
	/** Gives a point to the killer's team and ends the match at the winning score; true if it ended. */
	AMGameState* MGameState = GetMGameState();
	const FGenericTeamId KillerTeam = FGenericTeamId::GetTeamIdentifier(Killer ? Killer->GetPawn() : nullptr);
	if (!MGameState || KillerTeam == FGenericTeamId::NoTeam) return false;

	const int32 TeamScore = MGameState->AddTeamScore(KillerTeam.GetId());
	UE_LOG(LogMGame, Log, TEXT("[Server] Team %d scored, score %d:%d"), KillerTeam.GetId(), MGameState->GetTeamScore(0),
		MGameState->GetTeamScore(1));

	if (TeamScore < ScoreToWin) return false;
	EndMatch(KillerTeam.GetId());
	return true;
}

void AMGameMode::ScheduleRespawn(AMPlayerController* VictimController, const FString& KillerName) {
	/** Shows the death screen to the killed player with the server time of the respawn and starts the respawn timer. */
	const AMGameState* MGameState = GetMGameState();
	if (!VictimController || !MGameState) return;

	const float RespawnServerTime = MGameState->GetServerWorldTimeSeconds() + RespawnDelay;
	VictimController->Client_ShowDeathScreen(KillerName, RespawnServerTime);

	FTimerHandle RespawnTimer;
	GetWorldTimerManager().SetTimer(RespawnTimer,
		FTimerDelegate::CreateUObject(this, &AMGameMode::RespawnPlayer, TWeakObjectPtr<AController>(VictimController)),
		RespawnDelay, false);
	UE_LOG(LogMGame, Log, TEXT("[Server] %s will respawn in %.0fs"),
		VictimController->PlayerState ? *VictimController->PlayerState->GetPlayerName() : TEXT("unknown player"),
		RespawnDelay);
}

void AMGameMode::RespawnPlayer(TWeakObjectPtr<AController> Controller) {
	/** Removes the dead body and spawns a new character, unless the player left or the match ended. */
	if (!Controller.IsValid()) return;
	if (const AMGameState* MGameState = GetMGameState(); MGameState && MGameState->IsMatchOver()) return;

	if (APawn* DeadPawn = Controller->GetPawn()) {
		Controller->UnPossess();
		DeadPawn->Destroy();
	}
	RestartPlayer(Controller.Get());
	UE_LOG(LogMGame, Log, TEXT("[Server] %s respawned"),
		Controller->PlayerState ? *Controller->PlayerState->GetPlayerName() : TEXT("unknown player"));
}

void AMGameMode::OnMatchTimeUp() {
	/** Ends the match when the time limit runs out: the team with more points wins, equal points give a draw. */
	const AMGameState* MGameState = GetMGameState();
	if (!MGameState || MGameState->IsMatchOver()) return;

	const int32 ScoreTeam0 = MGameState->GetTeamScore(0);
	const int32 ScoreTeam1 = MGameState->GetTeamScore(1);
	UE_LOG(LogMGame, Log, TEXT("[Server] Time is up, score %d:%d"), ScoreTeam0, ScoreTeam1);
	EndMatch(ScoreTeam0 == ScoreTeam1 ? INDEX_NONE : (ScoreTeam0 > ScoreTeam1 ? 0 : 1));
}

void AMGameMode::EndMatch(int32 WinningTeam) {
	/** Ends the match: saves the result in the game state and stops every character. */
	AMGameState* MGameState = GetMGameState();
	if (!MGameState || MGameState->IsMatchOver()) return;

	MGameState->EndMatch(WinningTeam);
	GetWorldTimerManager().ClearTimer(MatchTimer);

	for (TActorIterator<AMCharacter> It(GetWorld()); It; ++It) {
		It->GetCharacterMovement()->DisableMovement();
	}

	const FString Result = WinningTeam == INDEX_NONE
		? TEXT("draw")
		: FString::Printf(TEXT("team %d wins"), WinningTeam);
	UE_LOG(LogMGame, Log, TEXT("[Server] Match over: %s %d:%d"), *Result, MGameState->GetTeamScore(0),
		MGameState->GetTeamScore(1));
}
