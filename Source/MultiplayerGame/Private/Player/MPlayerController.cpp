#include "Player/MPlayerController.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Bot/MBotComponent.h"
#include "Cheats/MCheatManager.h"
#include "Framework/MGameState.h"
#include "TimerManager.h"
#include "Widgets/DeathScreenWidget.h"
#include "Widgets/MatchHUDWidget.h"
#include "MLogCategories.h"

AMPlayerController::AMPlayerController(){
	/** Uses the project cheat manager that holds the test commands sending invalid requests. */
	CheatClass = UMCheatManager::StaticClass();
}

void AMPlayerController::BeginPlay(){
	/** Sets game-only input, shows the match HUD, listens for the match end and starts a bot. */
	Super::BeginPlay();

	if (IsLocalController()){
		AddCheats(true);
		UWidgetLayoutLibrary::RemoveAllWidgets(this);

		if (MatchHUDWidgetClass){
			MatchHUDWidget = CreateWidget<UMatchHUDWidget>(this, MatchHUDWidgetClass);
			MatchHUDWidget->AddToViewport();
		}
		BindMatchState();

		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);

		SetShowMouseCursor(false);
		bEnableClickEvents = false;
		bEnableMouseOverEvents = false;

		UE_LOG(LogMGame, Verbose, TEXT("[Client] Game input mode set"));

		if (GetNetMode() == NM_Client){
			GetWorldTimerManager().SetTimer(
				ClockSyncTimer, this, &AMPlayerController::RequestServerTime, ClockSyncInterval, true, 0.f);
		}
	}
	UMBotComponent::AddToController(this);
}

void AMPlayerController::OnPossess(APawn* NewPawn){

	Super::OnPossess(NewPawn);

	UE_LOG(LogMGame, Verbose, TEXT("[Server] %s possessed %s"), *GetName(), *GetNameSafe(NewPawn));
}

void AMPlayerController::AcknowledgePossession(APawn* NewPawn){

	/** Hides the death screen once the client takes control of the respawned character. */
	Super::AcknowledgePossession(NewPawn);

	HideDeathScreen();
	UE_LOG(LogMGame, Verbose, TEXT("[Client] %s acknowledged %s"), *GetName(), *GetNameSafe(NewPawn));
}

void AMPlayerController::Client_ShowDeathScreen_Implementation(const FString& KillerName, float RespawnServerTime){
	/** Shows the death screen with the killer and the respawn countdown on the owning client. */
	UE_LOG(LogMGame, Log, TEXT("[Client] Died, killed by %s, respawn at server time %.1f"),
		KillerName.IsEmpty() ? TEXT("someone") : *KillerName, RespawnServerTime);
	if (!DeathScreenWidgetClass) return;

	if (!DeathScreenWidget) DeathScreenWidget = CreateWidget<UDeathScreenWidget>(this, DeathScreenWidgetClass);
	if (!DeathScreenWidget->IsInViewport()) DeathScreenWidget->AddToViewport();
	DeathScreenWidget->Show(KillerName, RespawnServerTime);
}

void AMPlayerController::BindMatchState(){
	/** Subscribes to the match end in the game state and handles a match that has already ended. */
	AMGameState* MGameState = GetWorld()->GetGameState<AMGameState>();
	if (!MGameState) return;

	MGameState->OnMatchOver.AddUObject(this, &AMPlayerController::HandleMatchOver);
	if (MGameState->IsMatchOver()) HandleMatchOver(MGameState->GetWinningTeam());
}

void AMPlayerController::HandleMatchOver(int32 WinningTeam){
	/** Turns off input, hides the death screen and shows the match result on the client. */
	UE_LOG(LogMGame, Log, TEXT("[Client] Match over, winning team %d"), WinningTeam);

	if (APawn* ControlledPawn = GetPawn()) ControlledPawn->DisableInput(this);
	HideDeathScreen();
	if (MatchHUDWidget) MatchHUDWidget->ShowResult(WinningTeam);
}

void AMPlayerController::HideDeathScreen(){
	/** Removes the death screen from the viewport if it is shown. */
	if (DeathScreenWidget) DeathScreenWidget->RemoveFromParent();
}

void AMPlayerController::RequestServerTime(){
	/** Sends the client time to the server once per interval to measure the round trip time and the server clock. */
	Server_RequestServerTime(GetWorld()->GetTimeSeconds());
}

void AMPlayerController::Server_RequestServerTime_Implementation(double ClientTime){
	/** Answers a clock measurement with the current server time. */
	Client_ReportServerTime(ClientTime, GetWorld()->GetTimeSeconds());
}

void AMPlayerController::Client_ReportServerTime_Implementation(double ClientTime, double ServerTime){
	/** Adds the answered measurement to the clock estimate. */
	ClockSync.AddSample(ClientTime, ServerTime, GetWorld()->GetTimeSeconds());
}

double AMPlayerController::GetSeenServerTime() const{
	/** Returns the server time the client sees now: estimated server clock minus half the round trip. */
	const UWorld* World = GetWorld();
	if (GetNetMode() != NM_Client) return World->GetTimeSeconds();
	if (!ClockSync.HasSamples()){
		const AGameStateBase* GameState = World->GetGameState();
		return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	}
	return ClockSync.GetServerTime(World->GetTimeSeconds()) - ClockSync.GetRoundTripTime() * 0.5;
}
