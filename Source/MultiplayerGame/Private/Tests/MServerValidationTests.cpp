#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/AutomationCommon.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Online/CoreOnline.h"
#include "Bot/MBotComponent.h"
#include "Character/MCharacterMovementComponent.h"
#include "Framework/LobbyGameMode.h"
#include "Player/MPlayerController.h"
#include "Player/MClockSync.h"
#include "Character/MCharacter.h"
#include "Framework/MGameMode.h"
#include "Framework/MGameState.h"
#include "Framework/MTeamStatics.h"
#include "Player/LobbyPlayerController.h"
#include "Player/MPlayerState.h"
#include "Player/PlayerInfoTypes.h"

constexpr EAutomationTestFlags MTestFlags = EAutomationTestFlags_ApplicationContextMask
	| EAutomationTestFlags::ProductFilter;

/** Unique player ID used in tests, because players without an online subsystem would all share the same empty ID. */
class FMTestNetId : public FUniqueNetId {
public:
	explicit FMTestNetId(const FString& InId) : Id(InId) {}
	virtual FName GetType() const override { return FName(TEXT("MTest")); }
	virtual const uint8* GetBytes() const override { return reinterpret_cast<const uint8*>(*Id); }
	virtual int32 GetSize() const override { return Id.Len() * sizeof(TCHAR); }
	virtual bool IsValid() const override { return !Id.IsEmpty(); }
	virtual FString ToString() const override { return Id; }
	virtual FString ToDebugString() const override { return Id; }

private:
	FString Id;
};

/** Gives the tests access to the private server-side validation code; declared as a friend in the tested classes. */
struct FMTestAccess {
	static bool CanTakeSlot(const AMGameState* GameState, const APlayerState* Player, uint8 Slot, FString& OutReason) {
		return GameState->CanTakeSlot(Player, Slot, OutReason);
	}
	static void RequestSlotRpc(ALobbyPlayerController* Controller, uint8 Slot) {
		Controller->Server_RequestSlotSelectionChange_Implementation(Slot);
	}
	static float GetSlotRequestMinInterval(const ALobbyPlayerController* Controller) {
		return Controller->SlotRequestMinInterval;
	}

	static void AttackRpc(AMCharacter* Character) {
		Character->Server_Attack_Implementation(Character->GetWorld()->GetTimeSeconds());
	}
	static void AttackRpcAt(AMCharacter* Character, double ClientServerTime) {
		Character->Server_Attack_Implementation(ClientServerTime);
	}
	static void RecordLocation(AMCharacter* Character) { Character->RecordLocation(); }
	static float GetMaxRewindTime(const AMCharacter* Character) { return Character->MaxRewindTime; }
	static float GetMaxClientTimeAhead(const AMCharacter* Character) { return Character->MaxClientTimeAhead; }
	static void ReportHealthRpc(AMCharacter* Character, float ClientHealth) {
		Character->Server_ReportHealth_Implementation(ClientHealth);
	}
	static float GetHealth(const AMCharacter* Character) { return Character->Health; }
	static float GetMaxHealth(const AMCharacter* Character) { return Character->MaxHealth; }
	static void SetHealth(AMCharacter* Character, float Health) { Character->Health = Health; }
	static float GetAttackDamage(const AMCharacter* Character) { return Character->AttackDamage; }
	static float GetBotDamageMultiplier(const AMCharacter* Character) { return Character->BotDamageMultiplier; }
	static float GetAttackCooldown(const AMCharacter* Character) { return Character->AttackCooldown; }
	static float GetAttackCooldownTolerance(const AMCharacter* Character) { return Character->AttackCooldownTolerance; }

	static EHitDirection GetHitDirection(const AMCharacter* Character, const AActor* Causer) {
		return Character->GetHitDirection(Causer);
	}

	static void RecordCorrection(UMCharacterMovementComponent* Movement, float Error) {
		Movement->RecordCorrection(Error);
	}
	static int32 GetPendingCorrections(const UMCharacterMovementComponent* Movement) {
		return Movement->PendingCorrections;
	}
	static float GetCorrectionLogInterval(const UMCharacterMovementComponent* Movement) {
		return Movement->CorrectionLogInterval;
	}

	static int32 GetScoreToWin(const AMGameMode* GameMode) { return GameMode->ScoreToWin; }
	static float GetRespawnDelay(const AMGameMode* GameMode) { return GameMode->RespawnDelay; }
	static void MatchTimeUp(AMGameMode* GameMode) { GameMode->OnMatchTimeUp(); }
	static FString MakePlayerName(AMGameMode* GameMode, bool bIsBot) { return GameMode->MakePlayerName(bIsBot); }

	static int32 GetNextStartCountdown(bool bStartConditionsMet, int32 Countdown, int32 Duration) {
		return ALobbyGameMode::GetNextStartCountdown(bStartConditionsMet, Countdown, Duration);
	}
	static int32 GetStartCountdownDuration(const ALobbyGameMode* GameMode) { return GameMode->StartCountdownDuration; }
	static void SetExpectedPlayerCount(ALobbyGameMode* GameMode, int32 Count) { GameMode->ExpectedPlayerCount = Count; }
	static bool ParseExpectedPlayerCount(const TCHAR* CommandLine, int32& OutCount) {
		return ALobbyGameMode::ParseExpectedPlayerCount(CommandLine, OutCount);
	}
	static bool IsBotConnection(const FString& Options) { return AMGameMode::IsBotConnection(Options); }
	static bool ParseScoreToWin(const TCHAR* CommandLine, int32& OutScore) {
		return AMGameMode::ParseScoreToWin(CommandLine, OutScore);
	}
	static bool AreStartConditionsMet(const ALobbyGameMode* GameMode, const AMGameState* GameState) {
		return GameMode->AreStartConditionsMet(GameState);
	}
	static void UpdateStartCountdown(ALobbyGameMode* GameMode) { GameMode->UpdateStartCountdown(); }

	static int32 ChooseFreeSlot(const UMBotComponent* Bot, const AMGameState* GameState) {
		return Bot->ChooseFreeSlot(GameState);
	}
	static int32 ChooseBalancingSlot(
		const UMBotComponent* Bot, const AMGameState* GameState, const FPlayerSelection& Own) {
		return Bot->ChooseBalancingSlot(GameState, Own);
	}
	static AMCharacter* FindNearestEnemy(const UMBotComponent* Bot, const AMCharacter* Character) {
		return Bot->FindNearestEnemy(Character);
	}
	static void UpdateTarget(UMBotComponent* Bot, const AMCharacter* Character) { Bot->UpdateTarget(Character); }
	static AMCharacter* GetTarget(const UMBotComponent* Bot) { return Bot->Target.Get(); }
	static float GetTargetAcquiredTime(const UMBotComponent* Bot) { return Bot->TargetAcquiredTime; }
	static bool CanAttackTarget(const UMBotComponent* Bot, const AMCharacter* Character) {
		return Bot->CanAttackTarget(Character);
	}
	static float GetReactionTime(const UMBotComponent* Bot) { return Bot->ReactionTime; }
	static float GetAttackReach(const UMBotComponent* Bot, const AMCharacter* Character) {
		return Character->GetAttackRange() * Bot->AttackRangeFactor;
	}
};

/** Temporary game world without networking; every actor spawned in it has authority, so it behaves like the server. */
class FMTestWorld : public FTestWorldWrapper {
public:
	FMTestWorld() {
		/** Creates a game world with the match game mode, like on the server. */
		CreateTestWorld(EWorldType::Game);
		FURL URL;
		URL.AddOption(TEXT("game=/Script/MultiplayerGame.MGameMode"));
		World()->SetGameMode(URL);
	}

	UWorld* World() const {
		/** Returns the test world. */
		return GetTestWorld();
	}

	AMGameMode* GameMode() const {
		/** Returns the game mode of the test world. */
		return Cast<AMGameMode>(World()->GetAuthGameMode());
	}

	AMGameState* SpawnGameState() {
		/** Spawns the game state and sets it on the world and the game mode. */
		AMGameState* GameState = World()->SpawnActor<AMGameState>();
		World()->SetGameState(GameState);
		if (AMGameMode* Mode = GameMode()) Mode->GameState = GameState;
		return GameState;
	}

	AMPlayerState* AddPlayer(const FString& Name, bool bBot = false) {
		/** Spawns a player state with its own unique ID and adds it to the game state. */
		AMPlayerState* Player = World()->SpawnActor<AMPlayerState>();
		Player->SetPlayerName(Name);
		const FUniqueNetIdRef UniqueId = MakeShared<FMTestNetId>(Name);
		Player->SetUniqueId(FUniqueNetIdRepl(UniqueId));
		Player->SetIsABot(bBot);
		if (AGameStateBase* GameState = World()->GetGameState()) GameState->AddPlayerState(Player);
		return Player;
	}

	AMCharacter* SpawnCharacter(const FString& Name, uint8 Team, const FVector& Location, bool bBot = false) {
		/** Spawns a character of the team facing +X, owned by a new player. */
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AMCharacter* Character = World()->SpawnActor<AMCharacter>(
			AMCharacter::StaticClass(), Location, FRotator::ZeroRotator, Params);
		Character->SetGenericTeamId(FGenericTeamId(Team));
		Character->SetPlayerState(AddPlayer(Name, bBot));
		return Character;
	}

	void Advance(float Seconds) {
		/** Runs the world for the given time in 0.1 s frames, firing the server timers. */
		constexpr float FrameTime = 0.1f;
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += FrameTime) {
			GFrameCounter++;
			World()->Tick(LEVELTICK_All, FMath::Min(FrameTime, Seconds - Elapsed));
		}
	}

	void SetTime(double Seconds) {
		/** Ticks the world once and moves the world clock used by the time checks. */
		TickTestWorld();
		World()->TimeSeconds = Seconds;
	}
};

static const FPlayerSelection* FindSelection(const AMGameState* GameState, const APlayerState* Player) {
	/** Returns the slot selection of the player, or nullptr when the player holds no slot. */
	return GameState->GetPlayerSelectionChange().FindByPredicate([Player](const FPlayerSelection& Selection) {
		return Selection.BelongsToPlayer(Player);
	});
}

static int32 GetSlotOf(const AMGameState* GameState, const APlayerState* Player) {
	/** Returns the slot held by the player, or INDEX_NONE. */
	const FPlayerSelection* Selection = FindSelection(GameState, Player);
	return Selection ? Selection->GetSlot() : INDEX_NONE;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMTeamStaticsTest, "MultiplayerGame.Lobby.SlotsAndTeams", MTestFlags)
bool FMTeamStaticsTest::RunTest(const FString& Parameters) {
	/** Slots 0-4 belong to team 0, slots 5-9 to team 1, other slots do not exist. */
	TestEqual(TEXT("Slot count"), (int32)UMTeamStatics::GetSlotCount(), 10);
	for (uint8 Slot = 0; Slot < 10; Slot++) {
		TestTrue(FString::Printf(TEXT("Slot %d is valid"), Slot), UMTeamStatics::IsValidSlot(Slot));
		TestEqual(FString::Printf(TEXT("Team of slot %d"), Slot), (int32)UMTeamStatics::GetTeamForSlot(Slot),
			Slot < 5 ? 0 : 1);
	}
	TestFalse(TEXT("Slot 10 is invalid"), UMTeamStatics::IsValidSlot(10));
	TestFalse(TEXT("Slot 255 is invalid"), UMTeamStatics::IsValidSlot(255));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotAcceptTest, "MultiplayerGame.Lobby.AcceptsFreeSlot", MTestFlags)
bool FMSlotAcceptTest::RunTest(const FString& Parameters) {
	/** A free slot is given to the player with its team; moving to another slot frees the old one. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMPlayerState* Player = TestWorld.AddPlayer(TEXT("Player1"));

	GameState->RequestPlayerSelectionChange(Player, 2);
	TestEqual(TEXT("Player holds slot 2"), GetSlotOf(GameState, Player), 2);
	TestEqual(TEXT("Player is in team 0"), (int32)Player->GetTeamID().GetId(), 0);

	GameState->RequestPlayerSelectionChange(Player, 7);
	TestEqual(TEXT("Player moved to slot 7"), GetSlotOf(GameState, Player), 7);
	TestEqual(TEXT("Player is in team 1"), (int32)Player->GetTeamID().GetId(), 1);
	TestFalse(TEXT("Slot 2 was freed"), GameState->IsSlotTaken(2));
	TestEqual(TEXT("Player holds one slot"), GameState->GetPlayerSelectionChange().Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotInvalidTest, "MultiplayerGame.Lobby.RejectsInvalidSlot", MTestFlags)
bool FMSlotInvalidTest::RunTest(const FString& Parameters) {
	/** A slot outside 0-9 is rejected and the player gets no slot and no team. */
	AddExpectedMessagePlain(TEXT("rejected: the slot does not exist"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 2);
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMPlayerState* Player = TestWorld.AddPlayer(TEXT("Player1"));

	GameState->RequestPlayerSelectionChange(Player, 10);
	GameState->RequestPlayerSelectionChange(Player, 255);
	TestEqual(TEXT("No slot taken"), GameState->GetPlayerSelectionChange().Num(), 0);
	TestTrue(TEXT("Player has no team"), Player->GetTeamID() == FGenericTeamId::NoTeam);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotTakenTest, "MultiplayerGame.Lobby.RejectsTakenSlot", MTestFlags)
bool FMSlotTakenTest::RunTest(const FString& Parameters) {
	/** A slot held by another player is rejected; the owner keeps it. */
	AddExpectedMessagePlain(TEXT("Player2 asked for slot 3, rejected: the slot is taken"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));

	GameState->RequestPlayerSelectionChange(Player1, 3);
	GameState->RequestPlayerSelectionChange(Player2, 3);
	TestEqual(TEXT("Player1 keeps slot 3"), GetSlotOf(GameState, Player1), 3);
	TestEqual(TEXT("Player2 has no slot"), GetSlotOf(GameState, Player2), (int32)INDEX_NONE);
	TestTrue(TEXT("Player2 has no team"), Player2->GetTeamID() == FGenericTeamId::NoTeam);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotCountdownTest, "MultiplayerGame.Lobby.CountdownKeepsBothTeams", MTestFlags)
bool FMSlotCountdownTest::RunTest(const FString& Parameters) {
	/** During the countdown a move that empties a team is rejected; at zero every move is. */
	AddExpectedMessagePlain(TEXT("rejected: the move would leave a team empty during the start countdown"),
		ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
	AddExpectedMessagePlain(TEXT("rejected: the match is already starting"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));
	AMPlayerState* Player3 = TestWorld.AddPlayer(TEXT("Player3"));

	GameState->RequestPlayerSelectionChange(Player1, 0);
	GameState->RequestPlayerSelectionChange(Player2, 5);
	GameState->SetStartCountdown(3);

	GameState->RequestPlayerSelectionChange(Player1, 6);
	TestEqual(TEXT("Player1 cannot leave team 0 empty"), GetSlotOf(GameState, Player1), 0);

	GameState->RequestPlayerSelectionChange(Player1, 1);
	TestEqual(TEXT("Player1 may move inside team 0"), GetSlotOf(GameState, Player1), 1);

	GameState->RequestPlayerSelectionChange(Player3, 7);
	TestEqual(TEXT("Player3 may join team 1"), GetSlotOf(GameState, Player3), 7);

	GameState->RequestPlayerSelectionChange(Player1, 8);
	TestEqual(TEXT("Player1 still cannot leave team 0 empty"), GetSlotOf(GameState, Player1), 1);

	GameState->RequestPlayerSelectionChange(Player2, 2);
	TestEqual(TEXT("Player2 may move to team 0, team 1 keeps Player3"), GetSlotOf(GameState, Player2), 2);

	GameState->SetStartCountdown(0);
	GameState->RequestPlayerSelectionChange(Player3, 9);
	TestEqual(TEXT("No move once the travel started"), GetSlotOf(GameState, Player3), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotLeaveTest, "MultiplayerGame.Lobby.LeavingPlayerFreesSlot", MTestFlags)
bool FMSlotLeaveTest::RunTest(const FString& Parameters) {
	/** The slot of a player who left becomes free for others; the other selections stay. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));

	GameState->RequestPlayerSelectionChange(Player1, 4);
	GameState->RequestPlayerSelectionChange(Player2, 5);
	GameState->RemovePlayerSelection(Player1);
	TestFalse(TEXT("Slot 4 is free"), GameState->IsSlotTaken(4));
	TestEqual(TEXT("Player2 keeps slot 5"), GetSlotOf(GameState, Player2), 5);

	GameState->RequestPlayerSelectionChange(Player2, 4);
	TestEqual(TEXT("Player2 may take the freed slot"), GetSlotOf(GameState, Player2), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMCanStartTest, "MultiplayerGame.Lobby.StartConditions", MTestFlags)
bool FMCanStartTest::RunTest(const FString& Parameters) {
	/** The match can start only when every player holds a slot and both teams have players. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	TestFalse(TEXT("Empty lobby"), GameState->CanStart());

	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));
	GameState->RequestPlayerSelectionChange(Player1, 0);
	TestFalse(TEXT("Player2 has no slot"), GameState->CanStart());

	GameState->RequestPlayerSelectionChange(Player2, 1);
	TestFalse(TEXT("Team 1 is empty"), GameState->CanStart());

	GameState->RequestPlayerSelectionChange(Player2, 9);
	TestTrue(TEXT("Both teams have players"), GameState->CanStart());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSlotRateLimitTest, "MultiplayerGame.Lobby.RejectsTooFrequentRequests", MTestFlags)
bool FMSlotRateLimitTest::RunTest(const FString& Parameters) {
	/** The slot RPC rejects a request sent before the minimum interval has passed and accepts the next one after it. */
	AddExpectedMessagePlain(TEXT("Rejected slot request from Player1: too many requests"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	ALobbyPlayerController* Controller = TestWorld.World()->SpawnActor<ALobbyPlayerController>();
	AMPlayerState* Player = TestWorld.AddPlayer(TEXT("Player1"));
	Controller->PlayerState = Player;
	const float Interval = FMTestAccess::GetSlotRequestMinInterval(Controller);

	TestWorld.SetTime(10.0);
	FMTestAccess::RequestSlotRpc(Controller, 1);
	TestEqual(TEXT("First request accepted"), GetSlotOf(GameState, Player), 1);

	TestWorld.SetTime(10.0 + Interval * 0.5);
	FMTestAccess::RequestSlotRpc(Controller, 2);
	TestEqual(TEXT("Request within the interval rejected"), GetSlotOf(GameState, Player), 1);

	TestWorld.SetTime(10.0 + Interval * 1.5);
	FMTestAccess::RequestSlotRpc(Controller, 2);
	TestEqual(TEXT("Request after the interval accepted"), GetSlotOf(GameState, Player), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSelectionTest, "MultiplayerGame.Lobby.SelectionOwnership", MTestFlags)
bool FMSelectionTest::RunTest(const FString& Parameters) {
	/** A selection belongs only to the player with the same unique ID and is valid only with a real player and slot. */
	FMTestWorld TestWorld;
	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));

	const FPlayerSelection Selection(3, Player1);
	TestTrue(TEXT("Belongs to Player1"), Selection.BelongsToPlayer(Player1));
	TestFalse(TEXT("Does not belong to Player2"), Selection.BelongsToPlayer(Player2));
	TestFalse(TEXT("Does not belong to nobody"), Selection.BelongsToPlayer(nullptr));
	TestTrue(TEXT("Valid selection"), Selection.HasValidPlayerAndSlot());
	TestFalse(TEXT("Invalid slot"), FPlayerSelection(10, Player1).HasValidPlayerAndSlot());
	TestFalse(TEXT("Empty selection"), FPlayerSelection().HasValidPlayerAndSlot());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMAttackTargetsTest, "MultiplayerGame.Combat.AttackHitsOnlyEnemiesInRange", MTestFlags)
bool FMAttackTargetsTest::RunTest(const FString& Parameters) {
	/** The attack damages only enemies in front within range. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Enemy"), 1, FVector(100, -80, 0));
	AMCharacter* Ally = TestWorld.SpawnCharacter(TEXT("Ally"), 0, FVector(100, 80, 0));
	AMCharacter* FarEnemy = TestWorld.SpawnCharacter(TEXT("FarEnemy"), 1, FVector(400, 0, 0));
	AMCharacter* EnemyBehind = TestWorld.SpawnCharacter(TEXT("EnemyBehind"), 1, FVector(-150, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Enemy in front is hit"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);
	TestEqual(TEXT("Ally is not hit"), FMTestAccess::GetHealth(Ally), MaxHealth);
	TestEqual(TEXT("Enemy out of range is not hit"), FMTestAccess::GetHealth(FarEnemy), MaxHealth);
	TestEqual(TEXT("Enemy behind is not hit"), FMTestAccess::GetHealth(EnemyBehind), MaxHealth);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotDamageTest, "MultiplayerGame.Combat.BotDealsReducedDamage", MTestFlags)
bool FMBotDamageTest::RunTest(const FString& Parameters) {
	/** A bot deals the player damage multiplied by the bot damage multiplier. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Bot = TestWorld.SpawnCharacter(TEXT("Bot1"), 0, FVector(0, 0, 0), true);
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player1"), 1, FVector(100, 0, 0));
	const float Expected = FMTestAccess::GetMaxHealth(Enemy)
		- FMTestAccess::GetAttackDamage(Bot) * FMTestAccess::GetBotDamageMultiplier(Bot);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Bot);
	TestEqual(TEXT("Enemy lost the reduced damage"), FMTestAccess::GetHealth(Enemy), Expected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMCooldownTest, "MultiplayerGame.Combat.RejectsAttackBeforeCooldown", MTestFlags)
bool FMCooldownTest::RunTest(const FString& Parameters) {
	/** An attack before the cooldown minus the tolerance is rejected; within the tolerance it is accepted. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: cooldown not finished"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 2);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);
	const float Cooldown = FMTestAccess::GetAttackCooldown(Attacker);
	const float Tolerance = FMTestAccess::GetAttackCooldownTolerance(Attacker);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("First attack accepted"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	TestWorld.SetTime(10.0 + Cooldown * 0.5);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Attack during the cooldown rejected"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	const double SecondAttackTime = 10.0 + Cooldown - Tolerance * 0.5;
	TestWorld.SetTime(SecondAttackTime);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Attack within the tolerance accepted"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);

	TestWorld.SetTime(SecondAttackTime + Cooldown - Tolerance * 1.5);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(
		TEXT("Attack just before the tolerance rejected"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMDeadAttackTest, "MultiplayerGame.Combat.RejectsAttackOfDeadCharacter", MTestFlags)
bool FMDeadAttackTest::RunTest(const FString& Parameters) {
	/** A dead character cannot attack. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: character is dead"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	FMTestAccess::SetHealth(Attacker, 0.f);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Enemy keeps full health"), FMTestAccess::GetHealth(Enemy), FMTestAccess::GetMaxHealth(Enemy));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMMatchOverAttackTest, "MultiplayerGame.Combat.RejectsAttackAfterMatchEnd", MTestFlags)
bool FMMatchOverAttackTest::RunTest(const FString& Parameters) {
	/** No attack is accepted once the match is over. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: match is over"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	GameState->EndMatch(0);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Enemy keeps full health"), FMTestAccess::GetHealth(Enemy), FMTestAccess::GetMaxHealth(Enemy));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMHealthReportTest, "MultiplayerGame.Combat.IgnoresHealthFromClient", MTestFlags)
bool FMHealthReportTest::RunTest(const FString& Parameters) {
	/** Health sent by a client never changes the health kept on the server. */
	AddExpectedMessagePlain(TEXT("Rejected health change from Player1: client reported 1000"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 2);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Character = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));

	FMTestAccess::ReportHealthRpc(Character, 1000.f);
	TestEqual(TEXT("Full health unchanged"), FMTestAccess::GetHealth(Character), FMTestAccess::GetMaxHealth(Character));

	FMTestAccess::SetHealth(Character, 20.f);
	FMTestAccess::ReportHealthRpc(Character, 1000.f);
	TestEqual(TEXT("Low health unchanged"), FMTestAccess::GetHealth(Character), 20.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMKillTest, "MultiplayerGame.Combat.HealthDropsToZeroAndStops", MTestFlags)
bool FMKillTest::RunTest(const FString& Parameters) {
	/** Hits lower the health down to exactly zero and kill the character; a dead character is no longer a target. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	FMTestAccess::SetHealth(Enemy, FMTestAccess::GetAttackDamage(Attacker) * 0.5f);

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Health clamped to zero"), FMTestAccess::GetHealth(Enemy), 0.f);
	TestTrue(TEXT("Enemy is dead"), Enemy->IsDead());

	TestWorld.SetTime(20.0);
	FMTestAccess::AttackRpc(Attacker);
	TestEqual(TEXT("Dead enemy is not hit again"), FMTestAccess::GetHealth(Enemy), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMScoreTest, "MultiplayerGame.Match.KillScoresAndEndsMatch", MTestFlags)
bool FMScoreTest::RunTest(const FString& Parameters) {
	/** Kills score for the killer's team; the score limit ends the match; later kills change nothing. */
	FMTestWorld TestWorld;
	AMGameMode* GameMode = TestWorld.GameMode();
	AMGameState* GameState = TestWorld.SpawnGameState();
	if (!TestNotNull(TEXT("Game mode"), GameMode)) return false;

	AMCharacter* Victim = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* KillerCharacter = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(500, 0, 0));
	APlayerController* Killer = TestWorld.World()->SpawnActor<APlayerController>();
	Killer->SetPawn(KillerCharacter);
	const int32 ScoreToWin = FMTestAccess::GetScoreToWin(GameMode);

	GameMode->CharacterKilled(Victim, nullptr);
	TestEqual(TEXT("Kill without a killer gives no point"), GameState->GetTeamScore(1) + GameState->GetTeamScore(0), 0);

	for (int32 Kill = 1; Kill < ScoreToWin; Kill++) GameMode->CharacterKilled(Victim, Killer);
	TestEqual(TEXT("Team 1 scored"), GameState->GetTeamScore(1), ScoreToWin - 1);
	TestEqual(TEXT("Team 0 did not score"), GameState->GetTeamScore(0), 0);
	TestFalse(TEXT("Match goes on below the limit"), GameState->IsMatchOver());

	GameMode->CharacterKilled(Victim, Killer);
	TestTrue(TEXT("Match over at the limit"), GameState->IsMatchOver());
	TestEqual(TEXT("Team 1 wins"), GameState->GetWinningTeam(), 1);

	GameMode->CharacterKilled(Victim, Killer);
	TestEqual(TEXT("No points after the end"), GameState->GetTeamScore(1), ScoreToWin);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMTimeUpTest, "MultiplayerGame.Match.TimeLimitDecidesWinner", MTestFlags)
bool FMTimeUpTest::RunTest(const FString& Parameters) {
	/** When the time runs out the team with more points wins and equal points give a draw. */
	const int32 Cases[][3] = {{1, 0, 0}, {0, 1, 1}, {1, 1, INDEX_NONE}, {0, 0, INDEX_NONE}};
	for (const int32* Case : Cases) {
		FMTestWorld TestWorld;
		AMGameMode* GameMode = TestWorld.GameMode();
		AMGameState* GameState = TestWorld.SpawnGameState();
		if (!TestNotNull(TEXT("Game mode"), GameMode)) return false;

		for (int32 Point = 0; Point < Case[0]; Point++) GameState->AddTeamScore(0);
		for (int32 Point = 0; Point < Case[1]; Point++) GameState->AddTeamScore(1);
		FMTestAccess::MatchTimeUp(GameMode);
		const FString What = FString::Printf(TEXT("Score %d:%d"), Case[0], Case[1]);
		TestTrue(What + TEXT(" ends the match"), GameState->IsMatchOver());
		TestEqual(What + TEXT(" winner"), GameState->GetWinningTeam(), Case[2]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMSpawnPointTest, "MultiplayerGame.Match.SpawnAtOwnTeamStart", MTestFlags)
bool FMSpawnPointTest::RunTest(const FString& Parameters) {
	/** A player spawns at their team's start farthest from living characters. */
	FMTestWorld TestWorld;
	AMGameMode* GameMode = TestWorld.GameMode();
	if (!TestNotNull(TEXT("Game mode"), GameMode)) return false;
	auto SpawnStart = [&TestWorld](const TCHAR* Tag, const FVector& Location) {
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		APlayerStart* Start = TestWorld.World()->SpawnActor<APlayerStart>(
			APlayerStart::StaticClass(), Location, FRotator::ZeroRotator, Params);
		Start->PlayerStartTag = Tag ? FName(Tag) : NAME_None;
		return Start;
	};
	SpawnStart(TEXT("Team0"), FVector(0, 0, 0));
	APlayerStart* Team0Far = SpawnStart(TEXT("Team0"), FVector(2000, 0, 0));
	APlayerStart* Team1Start = SpawnStart(TEXT("Team1"), FVector(5000, 0, 0));
	APlayerStart* Untagged = SpawnStart(nullptr, FVector(0, 5000, 0));

	TestWorld.SpawnCharacter(TEXT("Living"), 1, FVector(100, 0, 0));
	AMCharacter* Dead = TestWorld.SpawnCharacter(TEXT("Dead"), 1, FVector(2100, 0, 0));
	FMTestAccess::SetHealth(Dead, 0.f);

	auto ChooseFor = [&TestWorld, GameMode](const FString& Name, const FGenericTeamId& Team) {
		APlayerController* Controller = TestWorld.World()->SpawnActor<APlayerController>();
		AMPlayerState* Player = TestWorld.AddPlayer(Name);
		Player->SetTeamID(Team);
		Controller->PlayerState = Player;
		return GameMode->ChoosePlayerStart_Implementation(Controller);
	};
	TestTrue(TEXT("Team 0 start away from the living character, dead ones ignored"),
		ChooseFor(TEXT("Player1"), FGenericTeamId(0)) == Team0Far);
	TestTrue(TEXT("Team 1 start"), ChooseFor(TEXT("Player2"), FGenericTeamId(1)) == Team1Start);
	TestTrue(TEXT("Untagged start for a player without a team"),
		ChooseFor(TEXT("Player3"), FGenericTeamId::NoTeam) == Untagged);
	TestFalse(TEXT("Respawn always picks a new start"), GameMode->ShouldSpawnAtStartSpot(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMTravelTeamTest, "MultiplayerGame.Match.TeamKeptAcrossTravel", MTestFlags)
bool FMTravelTeamTest::RunTest(const FString& Parameters) {
	/** The team and the bot flag chosen in the lobby are copied to the new player state during seamless travel. */
	FMTestWorld TestWorld;
	AMPlayerState* LobbyPlayer = TestWorld.AddPlayer(TEXT("Bot1"), true);
	LobbyPlayer->SetTeamID(FGenericTeamId(1));
	AMPlayerState* MatchPlayer = TestWorld.World()->SpawnActor<AMPlayerState>();

	LobbyPlayer->CopyProperties(MatchPlayer);
	TestEqual(TEXT("Team copied"), (int32)MatchPlayer->GetTeamID().GetId(), 1);
	TestTrue(TEXT("Bot flag copied"), MatchPlayer->IsABot());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotFreeSlotTest, "MultiplayerGame.Bot.PicksSlotInSmallerTeam", MTestFlags)
bool FMBotFreeSlotTest::RunTest(const FString& Parameters) {
	/** A bot picks the first free slot of the smaller team, team 0 on a tie, and nothing when the lobby is full. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	const UMBotComponent* Bot = NewObject<UMBotComponent>();

	TestEqual(TEXT("Empty lobby"), FMTestAccess::ChooseFreeSlot(Bot, GameState), 0);

	GameState->RequestPlayerSelectionChange(TestWorld.AddPlayer(TEXT("Player1")), 0);
	TestEqual(TEXT("Team 0 bigger"), FMTestAccess::ChooseFreeSlot(Bot, GameState), 5);

	GameState->RequestPlayerSelectionChange(TestWorld.AddPlayer(TEXT("Player2")), 5);
	GameState->RequestPlayerSelectionChange(TestWorld.AddPlayer(TEXT("Player3")), 6);
	TestEqual(TEXT("Team 1 bigger"), FMTestAccess::ChooseFreeSlot(Bot, GameState), 1);

	for (uint8 Slot = 1; Slot < 10; Slot++) {
		if (!GameState->IsSlotTaken(Slot))
			GameState->RequestPlayerSelectionChange(TestWorld.AddPlayer(FString::Printf(TEXT("Filler%d"), Slot)), Slot);
	}
	TestEqual(TEXT("Full lobby"), FMTestAccess::ChooseFreeSlot(Bot, GameState), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotBalanceTest, "MultiplayerGame.Bot.BalancesTeams", MTestFlags)
bool FMBotBalanceTest::RunTest(const FString& Parameters) {
	/** Only the bot in the highest slot of a team bigger by at least two moves to the other team. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();
	const UMBotComponent* BotLogic = NewObject<UMBotComponent>();
	AMPlayerState* Player = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Bot1 = TestWorld.AddPlayer(TEXT("Bot1"), true);
	AMPlayerState* Bot2 = TestWorld.AddPlayer(TEXT("Bot2"), true);
	GameState->RequestPlayerSelectionChange(Player, 2);
	GameState->RequestPlayerSelectionChange(Bot1, 0);
	GameState->RequestPlayerSelectionChange(Bot2, 1);

	TestEqual(TEXT("Highest bot moves at 3:0"),
		FMTestAccess::ChooseBalancingSlot(BotLogic, GameState, *FindSelection(GameState, Bot2)), 5);
	TestEqual(TEXT("Lower bot waits at 3:0"),
		FMTestAccess::ChooseBalancingSlot(BotLogic, GameState, *FindSelection(GameState, Bot1)), (int32)INDEX_NONE);

	GameState->RequestPlayerSelectionChange(Bot2, 5);
	TestEqual(TEXT("No move at 2:1"),
		FMTestAccess::ChooseBalancingSlot(BotLogic, GameState, *FindSelection(GameState, Bot1)), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMCountdownStepTest, "MultiplayerGame.Lobby.CountdownSteps", MTestFlags)
bool FMCountdownStepTest::RunTest(const FString& Parameters) {
	/** The countdown goes from the full duration to 0 and resets to -1 when conditions fail. */
	TestEqual(TEXT("Not ready, no countdown"), FMTestAccess::GetNextStartCountdown(false, -1, 5), -1);
	TestEqual(TEXT("Ready, countdown starts"), FMTestAccess::GetNextStartCountdown(true, -1, 5), 5);
	TestEqual(TEXT("Countdown goes down"), FMTestAccess::GetNextStartCountdown(true, 5, 5), 4);
	TestEqual(TEXT("Last second leads to travel"), FMTestAccess::GetNextStartCountdown(true, 1, 5), 0);
	TestEqual(TEXT("Never below zero"), FMTestAccess::GetNextStartCountdown(true, 0, 5), 0);
	TestEqual(TEXT("Cancelled when conditions break"), FMTestAccess::GetNextStartCountdown(false, 3, 5), -1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMExpectedPlayersTest, "MultiplayerGame.Lobby.WaitsForExpectedPlayers", MTestFlags)
bool FMExpectedPlayersTest::RunTest(const FString& Parameters) {
	/** The countdown waits for -ExpectedPlayers and is cancelled when a player leaves. */
	FMTestWorld TestWorld;
	ALobbyGameMode* LobbyGameMode = TestWorld.World()->SpawnActor<ALobbyGameMode>();
	AMGameState* GameState = TestWorld.SpawnGameState();
	LobbyGameMode->GameState = GameState;
	FMTestAccess::SetExpectedPlayerCount(LobbyGameMode, 3);

	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));
	GameState->RequestPlayerSelectionChange(Player1, 0);
	GameState->RequestPlayerSelectionChange(Player2, 5);
	TestFalse(TEXT("Waiting for the third player"), FMTestAccess::AreStartConditionsMet(LobbyGameMode, GameState));
	FMTestAccess::UpdateStartCountdown(LobbyGameMode);
	TestEqual(TEXT("No countdown yet"), GameState->GetStartCountdown(), -1);

	AMPlayerState* Player3 = TestWorld.AddPlayer(TEXT("Player3"));
	GameState->RequestPlayerSelectionChange(Player3, 6);
	TestTrue(TEXT("All expected players ready"), FMTestAccess::AreStartConditionsMet(LobbyGameMode, GameState));
	FMTestAccess::UpdateStartCountdown(LobbyGameMode);
	TestEqual(TEXT("Countdown started"), GameState->GetStartCountdown(),
		FMTestAccess::GetStartCountdownDuration(LobbyGameMode));
	FMTestAccess::UpdateStartCountdown(LobbyGameMode);
	TestEqual(TEXT("Countdown advanced"), GameState->GetStartCountdown(),
		FMTestAccess::GetStartCountdownDuration(LobbyGameMode) - 1);

	GameState->RemovePlayerSelection(Player3);
	GameState->RemovePlayerState(Player3);
	FMTestAccess::UpdateStartCountdown(LobbyGameMode);
	TestEqual(TEXT("Countdown cancelled after a player left"), GameState->GetStartCountdown(), -1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMPlayerNameTest, "MultiplayerGame.Match.ServerNamesPlayers", MTestFlags)
bool FMPlayerNameTest::RunTest(const FString& Parameters) {
	/** The server names players and bots in their own join order, independent of what the client sends. */
	FMTestWorld TestWorld;
	AMGameMode* GameMode = TestWorld.GameMode();
	if (!TestNotNull(TEXT("Game mode"), GameMode)) return false;

	TestEqual(TEXT("First player"), FMTestAccess::MakePlayerName(GameMode, false), FString(TEXT("Player1")));
	TestEqual(TEXT("First bot"), FMTestAccess::MakePlayerName(GameMode, true), FString(TEXT("Bot1")));
	TestEqual(TEXT("Second player"), FMTestAccess::MakePlayerName(GameMode, false), FString(TEXT("Player2")));
	TestEqual(TEXT("Second bot"), FMTestAccess::MakePlayerName(GameMode, true), FString(TEXT("Bot2")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMTeamScoreTest, "MultiplayerGame.Match.ScoreOnlyForExistingTeams", MTestFlags)
bool FMTeamScoreTest::RunTest(const FString& Parameters) {
	/** Points can be given only to team 0 or 1; an unknown team gets nothing and changes no score. */
	FMTestWorld TestWorld;
	AMGameState* GameState = TestWorld.SpawnGameState();

	TestEqual(TEXT("Team 0 first point"), GameState->AddTeamScore(0), 1);
	TestEqual(TEXT("Team 1 first point"), GameState->AddTeamScore(1), 1);
	TestEqual(TEXT("Unknown team gets nothing"), GameState->AddTeamScore(2), 0);
	TestEqual(TEXT("Unknown team has no score"), GameState->GetTeamScore(2), 0);
	TestEqual(TEXT("Team 0 unchanged"), GameState->GetTeamScore(0), 1);
	TestEqual(TEXT("Team 1 unchanged"), GameState->GetTeamScore(1), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRespawnTest, "MultiplayerGame.Match.RespawnAfterDelay", MTestFlags)
bool FMRespawnTest::RunTest(const FString& Parameters) {
	/** A killed player respawns only after the server delay, and not after the match ends. */
	for (const bool bEndMatchFirst : {false, true}) {
		FMTestWorld TestWorld;
		AMGameMode* GameMode = TestWorld.GameMode();
		if (!TestNotNull(TEXT("Game mode"), GameMode)) return false;
		AMGameState* GameState = TestWorld.SpawnGameState();
		TestWorld.World()->SpawnActor<APlayerStart>(
			APlayerStart::StaticClass(), FVector(0, 0, 500), FRotator::ZeroRotator);

		AMPlayerController* Controller = TestWorld.World()->SpawnActor<AMPlayerController>();
		Controller->PlayerState = TestWorld.AddPlayer(TEXT("Player1"));
		AMCharacter* Victim = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(1000, 0, 0));
		Controller->Possess(Victim);
		const float Delay = FMTestAccess::GetRespawnDelay(GameMode);
		const FString What = bEndMatchFirst ? TEXT("Match ended: ") : TEXT("Match running: ");

		GameMode->CharacterKilled(Victim, nullptr);
		TestWorld.Advance(Delay * 0.5f);
		TestTrue(What + TEXT("no respawn before the delay"), Controller->GetPawn() == Victim);

		if (bEndMatchFirst) GameState->EndMatch(INDEX_NONE);
		TestWorld.Advance(Delay * 0.5f + 0.1f);
		if (bEndMatchFirst) {
			TestTrue(What + TEXT("no respawn"), Controller->GetPawn() == Victim);
		}
		else {
			TestTrue(What + TEXT("new character after the delay"),
				Controller->GetPawn() != nullptr && Controller->GetPawn() != Victim);
			TestTrue(What + TEXT("dead body removed"), !IsValid(Victim) || Victim->IsActorBeingDestroyed());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMHitDirectionTest, "MultiplayerGame.Combat.HitDirection", MTestFlags)
bool FMHitDirectionTest::RunTest(const FString& Parameters) {
	/** The server computes the hit reaction side from the attacker position. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Character = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(1000, 0, 0));

	const TPair<FVector, EHitDirection> Cases[] = {
		{FVector(300, 50, 0), EHitDirection::Front}, {FVector(-300, 50, 0), EHitDirection::Back},
		{FVector(50, 300, 0), EHitDirection::Right}, {FVector(50, -300, 0), EHitDirection::Left}};
	for (const TPair<FVector, EHitDirection>& Case : Cases) {
		Attacker->SetActorLocation(Case.Key, false, nullptr, ETeleportType::TeleportPhysics);
		TestEqual(FString::Printf(TEXT("Attacker at %s"), *Case.Key.ToString()),
			(int32)FMTestAccess::GetHitDirection(Character, Attacker), (int32)Case.Value);
	}
	TestEqual(TEXT("Unknown attacker"), (int32)FMTestAccess::GetHitDirection(Character, nullptr),
		(int32)EHitDirection::Front);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMPredictionTest, "MultiplayerGame.Combat.LocalAttackChecksCooldownAndDeath", MTestFlags)
bool FMPredictionTest::RunTest(const FString& Parameters) {
	/** The local attack respects the cooldown, without tolerance, and death. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);
	const float Cooldown = FMTestAccess::GetAttackCooldown(Attacker);

	TestWorld.SetTime(10.0);
	Attacker->RequestAttack();
	TestEqual(TEXT("First attack"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	TestWorld.SetTime(10.0 + Cooldown - FMTestAccess::GetAttackCooldownTolerance(Attacker) * 0.5);
	Attacker->RequestAttack();
	TestEqual(TEXT("No tolerance locally"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	TestWorld.SetTime(10.0 + Cooldown);
	Attacker->RequestAttack();
	TestEqual(TEXT("Attack after the full cooldown"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);

	FMTestAccess::SetHealth(Attacker, 0.f);
	TestWorld.SetTime(20.0);
	Attacker->RequestAttack();
	TestEqual(TEXT("Dead character does not attack"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMCorrectionLogTest, "MultiplayerGame.Combat.PositionCorrectionsLogged", MTestFlags)
bool FMCorrectionLogTest::RunTest(const FString& Parameters) {
	/** Position corrections are logged at most once per interval, with their count and largest error. */
	AddExpectedMessagePlain(
		TEXT("Corrected the position of Player1 1 time(s), largest error 5 cm"), ELogVerbosity::Warning);
	AddExpectedMessagePlain(
		TEXT("Corrected the position of Player1 3 time(s), largest error 20 cm"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Character = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	UMCharacterMovementComponent* Movement = Cast<UMCharacterMovementComponent>(Character->GetCharacterMovement());
	if (!TestNotNull(TEXT("Movement component"), Movement)) return false;
	const float Interval = FMTestAccess::GetCorrectionLogInterval(Movement);

	TestWorld.SetTime(10.0);
	FMTestAccess::RecordCorrection(Movement, 5.f);
	TestEqual(TEXT("First correction logged at once"), FMTestAccess::GetPendingCorrections(Movement), 0);

	TestWorld.SetTime(10.0 + Interval * 0.3);
	FMTestAccess::RecordCorrection(Movement, 20.f);
	FMTestAccess::RecordCorrection(Movement, 8.f);
	TestEqual(TEXT("Corrections collected within the interval"), FMTestAccess::GetPendingCorrections(Movement), 2);

	TestWorld.SetTime(10.0 + Interval * 1.1);
	FMTestAccess::RecordCorrection(Movement, 3.f);
	TestEqual(
		TEXT("Collected corrections logged after the interval"), FMTestAccess::GetPendingCorrections(Movement), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotTargetTest, "MultiplayerGame.Bot.TargetsNearestLivingEnemy", MTestFlags)
bool FMBotTargetTest::RunTest(const FString& Parameters) {
	/** A bot targets the nearest living enemy and switches at once when the target dies. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Character = TestWorld.SpawnCharacter(TEXT("Bot1"), 0, FVector(0, 0, 0), true);
	UMBotComponent* Bot = NewObject<UMBotComponent>(Character);
	TestWorld.SpawnCharacter(TEXT("Ally"), 0, FVector(100, 0, 0));
	AMCharacter* DeadEnemy = TestWorld.SpawnCharacter(TEXT("DeadEnemy"), 1, FVector(200, 0, 0));
	AMCharacter* NearEnemy = TestWorld.SpawnCharacter(TEXT("NearEnemy"), 1, FVector(0, 400, 0));
	AMCharacter* FarEnemy = TestWorld.SpawnCharacter(TEXT("FarEnemy"), 1, FVector(-800, 0, 0));
	FMTestAccess::SetHealth(DeadEnemy, 0.f);

	TestTrue(TEXT("Nearest living enemy"), FMTestAccess::FindNearestEnemy(Bot, Character) == NearEnemy);

	TestWorld.SetTime(10.0);
	FMTestAccess::UpdateTarget(Bot, Character);
	TestTrue(TEXT("Target picked"), FMTestAccess::GetTarget(Bot) == NearEnemy);
	TestEqual(TEXT("Time of picking remembered"), FMTestAccess::GetTargetAcquiredTime(Bot), 10.f);

	FMTestAccess::SetHealth(NearEnemy, 0.f);
	TestWorld.SetTime(10.1);
	FMTestAccess::UpdateTarget(Bot, Character);
	TestTrue(TEXT("Switched from the dead target"), FMTestAccess::GetTarget(Bot) == FarEnemy);

	FMTestAccess::SetHealth(FarEnemy, 0.f);
	TestNull(TEXT("No enemy left"), FMTestAccess::FindNearestEnemy(Bot, Character));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotAttackTest, "MultiplayerGame.Bot.AttacksInRangeAfterReaction", MTestFlags)
bool FMBotAttackTest::RunTest(const FString& Parameters) {
	/** A bot attacks only within its reach and after the reaction time. */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Character = TestWorld.SpawnCharacter(TEXT("Bot1"), 0, FVector(0, 0, 0), true);
	UMBotComponent* Bot = NewObject<UMBotComponent>(Character);
	TestFalse(TEXT("No target"), FMTestAccess::CanAttackTarget(Bot, Character));

	const float Reach = FMTestAccess::GetAttackReach(Bot, Character);
	const float Reaction = FMTestAccess::GetReactionTime(Bot);
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player1"), 1, FVector(Reach * 0.9f, 0, 0));
	TestWorld.SetTime(10.0);
	FMTestAccess::UpdateTarget(Bot, Character);

	TestWorld.SetTime(10.0 + Reaction * 0.5);
	TestFalse(TEXT("Still reacting"), FMTestAccess::CanAttackTarget(Bot, Character));

	TestWorld.SetTime(10.0 + Reaction * 1.1);
	TestTrue(TEXT("In reach after the reaction time"), FMTestAccess::CanAttackTarget(Bot, Character));

	Enemy->SetActorLocation(FVector(Reach * 1.5f, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
	TestFalse(TEXT("Out of reach"), FMTestAccess::CanAttackTarget(Bot, Character));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMBotFlagTest, "MultiplayerGame.Match.BotFlagFromConnection", MTestFlags)
bool FMBotFlagTest::RunTest(const FString& Parameters) {
	/** A connection is a bot only with the ?Bot URL option, not by its name. */
	TestTrue(TEXT("Bot option"), FMTestAccess::IsBotConnection(TEXT("?Name=X?Bot")));
	TestTrue(TEXT("Bot option first"), FMTestAccess::IsBotConnection(TEXT("?Bot?Name=X")));
	TestFalse(TEXT("No options"), FMTestAccess::IsBotConnection(TEXT("")));
	TestFalse(TEXT("Player"), FMTestAccess::IsBotConnection(TEXT("?Name=Player")));
	TestFalse(TEXT("Name containing Bot"), FMTestAccess::IsBotConnection(TEXT("?Name=Bot1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMExpectedArgTest, "MultiplayerGame.Lobby.ExpectedPlayersArgument", MTestFlags)
bool FMExpectedArgTest::RunTest(const FString& Parameters) {
	/** The player count to wait for is read from -ExpectedPlayers=N, 0 without it. */
	int32 Count = 0;
	TestTrue(TEXT("Argument found"),
		FMTestAccess::ParseExpectedPlayerCount(TEXT("L_Lobby -server -log -ExpectedPlayers=6 -port=7780"), Count));
	TestEqual(TEXT("Value read"), Count, 6);

	Count = 0;
	TestFalse(
		TEXT("No argument"), FMTestAccess::ParseExpectedPlayerCount(TEXT("L_Lobby -server -log -port=7780"), Count));
	TestEqual(TEXT("Count stays 0"), Count, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMCountdownEndTest, "MultiplayerGame.Lobby.CountdownEndLocksSlots", MTestFlags)
bool FMCountdownEndTest::RunTest(const FString& Parameters) {
	/** After the countdown reaches 0 (travel), no slot change is accepted. */
	AddExpectedMessagePlain(TEXT("rejected: the match is already starting"), ELogVerbosity::Warning,
		EAutomationExpectedMessageFlags::Contains, 2);
	FMTestWorld TestWorld;
	ALobbyGameMode* LobbyGameMode = TestWorld.World()->SpawnActor<ALobbyGameMode>();
	AMGameState* GameState = TestWorld.SpawnGameState();
	LobbyGameMode->GameState = GameState;
	AMPlayerState* Player1 = TestWorld.AddPlayer(TEXT("Player1"));
	AMPlayerState* Player2 = TestWorld.AddPlayer(TEXT("Player2"));
	GameState->RequestPlayerSelectionChange(Player1, 0);
	GameState->RequestPlayerSelectionChange(Player2, 5);

	const int32 Duration = FMTestAccess::GetStartCountdownDuration(LobbyGameMode);
	for (int32 Expected = Duration; Expected >= 1; Expected--) {
		FMTestAccess::UpdateStartCountdown(LobbyGameMode);
		TestEqual(FString::Printf(TEXT("Countdown %d"), Expected), GameState->GetStartCountdown(), Expected);
	}
	const int32 Last = FMTestAccess::GetNextStartCountdown(true, GameState->GetStartCountdown(), Duration);
	TestEqual(TEXT("After the last second comes the travel"), Last, 0);
	GameState->SetStartCountdown(Last);

	GameState->RequestPlayerSelectionChange(Player1, 1);
	GameState->RequestPlayerSelectionChange(TestWorld.AddPlayer(TEXT("Player3")), 2);
	TestEqual(TEXT("Player1 keeps slot 0"), GetSlotOf(GameState, Player1), 0);
	TestFalse(TEXT("Late player gets no slot"), GameState->IsSlotTaken(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMLateAttackTest, "MultiplayerGame.Combat.CooldownUsesClientTime", MTestFlags)
bool FMLateAttackTest::RunTest(const FString& Parameters) {
	/** The cooldown uses client attack times, so a late packet does not make the next attack too early. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: cooldown not finished"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);
	const float Cooldown = FMTestAccess::GetAttackCooldown(Attacker);

	TestWorld.SetTime(10.5);
	FMTestAccess::AttackRpcAt(Attacker, 10.0);
	TestEqual(TEXT("Late packet accepted"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	TestWorld.SetTime(10.0 + Cooldown * 0.5 + 0.55);
	FMTestAccess::AttackRpcAt(Attacker, 10.0 + Cooldown);
	TestEqual(
		TEXT("Next attack arriving soon after is accepted"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);

	FMTestAccess::AttackRpcAt(Attacker, 10.0 + Cooldown + 0.1);
	TestEqual(
		TEXT("Attack with a too close client time rejected"), FMTestAccess::GetHealth(Enemy), MaxHealth - 2 * Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMFutureTimeTest, "MultiplayerGame.Combat.RejectsTimeFromFuture", MTestFlags)
bool FMFutureTimeTest::RunTest(const FString& Parameters) {
	/** A client time ahead of the server clock is rejected. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: time is in the future"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));

	TestWorld.SetTime(10.0);
	FMTestAccess::AttackRpcAt(Attacker, 10.0 + FMTestAccess::GetMaxClientTimeAhead(Attacker) + 0.5);
	TestEqual(TEXT("Enemy keeps full health"), FMTestAccess::GetHealth(Enemy), FMTestAccess::GetMaxHealth(Enemy));

	FMTestAccess::AttackRpcAt(Attacker, 10.0 + FMTestAccess::GetMaxClientTimeAhead(Attacker) * 0.5);
	TestEqual(TEXT("Small clock difference accepted"), FMTestAccess::GetHealth(Enemy),
		FMTestAccess::GetMaxHealth(Enemy) - FMTestAccess::GetAttackDamage(Attacker));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMOldTimeTest, "MultiplayerGame.Combat.OldTimeLimitedToMaxRewind", MTestFlags)
bool FMOldTimeTest::RunTest(const FString& Parameters) {
	/** A client time older than the longest rewind is moved up to it. */
	AddExpectedMessagePlain(TEXT("Rejected attack from Player1: cooldown not finished"), ELogVerbosity::Warning);
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);

	TestWorld.SetTime(20.0);
	FMTestAccess::AttackRpcAt(Attacker, 5.0);
	TestEqual(TEXT("Old time accepted as the oldest allowed"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	FMTestAccess::AttackRpcAt(Attacker, 20.0);
	TestEqual(
		TEXT("Cooldown counted from the oldest allowed time"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRewindTest, "MultiplayerGame.Combat.HitCheckedWhereClientSawEnemy", MTestFlags)
bool FMRewindTest::RunTest(const FString& Parameters) {
	/** The hit is checked where the attacker saw the enemy (lag compensation). */
	FMTestWorld TestWorld;
	TestWorld.SpawnGameState();
	AMCharacter* Attacker = TestWorld.SpawnCharacter(TEXT("Player1"), 0, FVector(0, 0, 0));
	AMCharacter* SecondAttacker = TestWorld.SpawnCharacter(TEXT("Player3"), 0, FVector(0, 0, 0));
	AMCharacter* Enemy = TestWorld.SpawnCharacter(TEXT("Player2"), 1, FVector(100, 0, 0));
	const float MaxHealth = FMTestAccess::GetMaxHealth(Enemy);
	const float Damage = FMTestAccess::GetAttackDamage(Attacker);

	TestWorld.SetTime(10.0);
	FMTestAccess::RecordLocation(Enemy);
	Enemy->SetActorLocation(FVector(600, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
	TestWorld.SetTime(10.2);
	FMTestAccess::RecordLocation(Enemy);

	FMTestAccess::AttackRpcAt(Attacker, 10.0);
	TestEqual(TEXT("Hit where the attacker saw the enemy"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);

	FMTestAccess::AttackRpcAt(SecondAttacker, 10.2);
	TestEqual(TEXT("Miss where the enemy is now"), FMTestAccess::GetHealth(Enemy), MaxHealth - Damage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMClockSyncTest, "MultiplayerGame.Network.ClockSync", MTestFlags)
bool FMClockSyncTest::RunTest(const FString& Parameters) {
	/** The clock estimate uses the shortest round trip sample; the round trip time is averaged. */
	FMClockSync ClockSync;
	TestFalse(TEXT("No samples yet"), ClockSync.HasSamples());
	TestEqual(TEXT("No samples, no change"), ClockSync.GetServerTime(5.0), 5.0);

	ClockSync.AddSample(10.0, 50.05, 10.1);
	TestEqual(TEXT("Round trip"), ClockSync.GetRoundTripTime(), 0.1, 1e-6);
	TestEqual(TEXT("Server clock 40 s ahead"), ClockSync.GetServerTime(11.0), 51.0, 1e-6);

	ClockSync.AddSample(12.0, 52.25, 12.3);
	TestEqual(TEXT("Slow sample does not move the clock"), ClockSync.GetServerTime(11.0), 51.0, 1e-6);
	TestEqual(TEXT("Average round trip"), ClockSync.GetRoundTripTime(), 0.2, 1e-6);

	ClockSync.AddSample(13.0, 12.0, 12.9);
	TestEqual(TEXT("Answer before the request ignored"), ClockSync.GetRoundTripTime(), 0.2, 1e-6);

	for (int32 Index = 0; Index < FMClockSync::MaxSamples; Index++)
		ClockSync.AddSample(20.0 + Index, 60.15 + Index, 20.2 + Index);
	TestEqual(TEXT("Old samples dropped"), ClockSync.GetRoundTripTime(), 0.2, 1e-6);
	TestEqual(TEXT("Clock from the newest samples"), ClockSync.GetServerTime(30.0), 70.05, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMFrameStatsTest, "MultiplayerGame.Network.FrameStats", MTestFlags)
bool FMFrameStatsTest::RunTest(const FString& Parameters) {
	/** The performance log averages frame and busy time and keeps the longest frame. */
	FMFrameStats Stats;
	TestEqual(TEXT("No frames, no mean"), Stats.GetFrameMeanMs(), 0.0);

	Stats.Add(0.033, 0.030);
	Stats.Add(0.050, 0.010);
	TestEqual(TEXT("Mean frame"), Stats.GetFrameMeanMs(), 41.5, 1e-6);
	TestEqual(TEXT("Mean working time"), Stats.GetBusyMeanMs(), 21.5, 1e-6);
	TestEqual(TEXT("Longest frame"), Stats.FrameMax, 0.050, 1e-9);
	TestEqual(TEXT("Longest working time"), Stats.BusyMax, 0.040, 1e-9);

	Stats.Add(0.010, 0.020);
	TestEqual(TEXT("Idle longer than the frame counts as no work"), Stats.BusyMax, 0.040, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMScoreToWinArgTest, "MultiplayerGame.Match.ScoreToWinArgument", MTestFlags)
bool FMScoreToWinArgTest::RunTest(const FString& Parameters) {
	/** -ScoreToWin=N raises the kill limit; a missing or non-positive value keeps it. */
	int32 Score = 5;
	TestTrue(TEXT("Argument found"),
		FMTestAccess::ParseScoreToWin(TEXT("NewMap -server -ScoreToWin=1000 -port=7780"), Score));
	TestEqual(TEXT("Value read"), Score, 1000);

	Score = 5;
	TestFalse(TEXT("No argument"), FMTestAccess::ParseScoreToWin(TEXT("NewMap -server -port=7780"), Score));
	TestFalse(TEXT("Zero is ignored"), FMTestAccess::ParseScoreToWin(TEXT("NewMap -server -ScoreToWin=0"), Score));
	TestEqual(TEXT("Limit unchanged"), Score, 5);
	return true;
}

#endif
