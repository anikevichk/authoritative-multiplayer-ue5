// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Framework/MGameMode.h"
#include "Framework/MGameState.h"
#include "LobbyGameMode.generated.h"

/**
 * 
 */
UCLASS()
class ALobbyGameMode : public AMGameMode
{
	GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FMTestAccess;
#endif
public:
	ALobbyGameMode();
	virtual void BeginPlay() override;
	virtual void Logout(AController* Exiting) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	int32 StartCountdownDuration = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Lobby")
	FString GameMapPath = TEXT("/Game/Maps/NewMap");

	int32 ExpectedPlayerCount = 0;

	FTimerHandle StartCountdownTimer;
	void UpdateStartCountdown();
	bool AreStartConditionsMet(const AMGameState* MGameState) const;
	static int32 GetNextStartCountdown(bool bStartConditionsMet, int32 Countdown, int32 Duration);
	static bool ParseExpectedPlayerCount(const TCHAR* CommandLine, int32& OutCount);
};
