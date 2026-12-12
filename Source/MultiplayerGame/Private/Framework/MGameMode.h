// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Framework/MGameState.h"
#include "MGameMode.generated.h"

/**
 *
 */
/** Frame times collected on the server between two performance log entries. */
struct FMFrameStats{
	int32 Frames = 0;
	double FrameSum = 0.0;
	double FrameMax = 0.0;
	double BusySum = 0.0;
	double BusyMax = 0.0;

	void Add(double FrameSeconds, double IdleSeconds);
	double GetFrameMeanMs() const;
	double GetBusyMeanMs() const;
};

UCLASS()
class AMGameMode : public AGameModeBase
{
	GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FMTestAccess;
#endif

public:
	AMGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId,
		const FString& Options, const FString& Portal) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;

	void CharacterKilled(class AMCharacter* Victim, AController* Killer);

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	bool bMatchRulesEnabled = true;

private:
	int32 JoinedPlayerCount = 0;
	int32 JoinedBotCount = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Respawn")
	float RespawnDelay = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 ScoreToWin = 2;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float MatchDuration = 60.f;

	FTimerHandle MatchTimer;

	UPROPERTY(EditDefaultsOnly, Category = "Performance")
	float PerformanceLogInterval = 1.f;

	FTimerHandle PerformanceTimer;
	FMFrameStats FrameStats;
	uint32 LastInTotalBytes = 0;
	uint32 LastOutTotalBytes = 0;
	double LastPerformanceLogTime = 0.0;

	void LogPerformance();

	FString MakePlayerName(bool bIsBot);
	static bool IsBotConnection(const FString& Options);
	static bool ParseScoreToWin(const TCHAR* CommandLine, int32& OutScore);

	bool AwardKill(AController* Killer);
	void ScheduleRespawn(class AMPlayerController* VictimController, const FString& KillerName);
	void RespawnPlayer(TWeakObjectPtr<AController> Controller);
	void OnMatchTimeUp();
	void EndMatch(int32 WinningTeam);
	FORCEINLINE AMGameState* GetMGameState() const { return GetGameState<AMGameState>(); }
};
