#include "Framework/MGameState.h"
#include "Net/UnrealNetwork.h"
#include "MLogCategories.h"
#include "Framework/MTeamStatics.h"
#include "Player/MPlayerState.h"

void AMGameState::RequestPlayerSelectionChange(APlayerState* RequestingPlayer, uint8 DesiredSlot) {
	/** Moves a player to a free slot and sets their team. Server only. */
	if (!HasAuthority()) return;

	const FString PlayerName = RequestingPlayer ? RequestingPlayer->GetPlayerName() : TEXT("unknown player");
	FString RejectReason;
	if (!CanTakeSlot(RequestingPlayer, DesiredSlot, RejectReason)) {
		UE_LOG(LogMLobby, Warning, TEXT("[Server] %s asked for slot %d, rejected: %s"), *PlayerName, DesiredSlot,
			*RejectReason);
		return;
	}

	PlayerSelectionArray = GetSelectionsAfterMove(RequestingPlayer, DesiredSlot);
	LogStateValue(true, TEXT("Slot.") + PlayerName, DesiredSlot);

	if (AMPlayerState* MPlayerState = Cast<AMPlayerState>(RequestingPlayer)) {
		MPlayerState->SetTeamID(FGenericTeamId(UMTeamStatics::GetTeamForSlot(DesiredSlot)));
	}
	UE_LOG(LogMLobby, Log, TEXT("[Server] %s took slot %d, team %d"), *PlayerName, DesiredSlot,
		UMTeamStatics::GetTeamForSlot(DesiredSlot));

	OnPlayerSelectionUpdated.Broadcast(PlayerSelectionArray);
}

bool AMGameState::CanTakeSlot(const APlayerState* RequestingPlayer, uint8 DesiredSlot, FString& OutRejectReason) const {
	/** Checks whether the player may move to the slot; on rejection fills the reason used in the server log. */
	if (!UMTeamStatics::IsValidSlot(DesiredSlot)) {
		OutRejectReason = FString::Printf(TEXT("the slot does not exist (0-%d)"), UMTeamStatics::GetSlotCount() - 1);
		return false;
	}
	if (StartCountdown == 0) {
		OutRejectReason = TEXT("the match is already starting");
		return false;
	}
	if (IsSlotTaken(DesiredSlot)) {
		OutRejectReason = TEXT("the slot is taken");
		return false;
	}
	if (StartCountdown > 0 && !HasPlayersInBothTeams(GetSelectionsAfterMove(RequestingPlayer, DesiredSlot))) {
		OutRejectReason = TEXT("the move would leave a team empty during the start countdown");
		return false;
	}
	return true;
}

TArray<FPlayerSelection> AMGameState::GetSelectionsAfterMove(
	const APlayerState* RequestingPlayer, uint8 DesiredSlot) const {
	/** Returns a copy of the slot selections with the player moved to the slot or added to it. */
	TArray<FPlayerSelection> NewSelectionArray = PlayerSelectionArray;
	FPlayerSelection* PlayerSelectionPtr = NewSelectionArray.FindByPredicate(
		[&](const FPlayerSelection& PlayerSelection) { return PlayerSelection.BelongsToPlayer(RequestingPlayer); });

	if (PlayerSelectionPtr) PlayerSelectionPtr->SetSlot(DesiredSlot);
	else NewSelectionArray.Add(FPlayerSelection(DesiredSlot, RequestingPlayer));
	return NewSelectionArray;
}

void AMGameState::RemovePlayerSelection(const APlayerState* LeavingPlayer) {
	/** Frees the slot of a player who left the lobby. Server only. */
	if (!HasAuthority()) return;

	const int32 RemovedCount = PlayerSelectionArray.RemoveAll([&](const FPlayerSelection& PlayerSelection) {
		return PlayerSelection.BelongsToPlayer(LeavingPlayer);
	});

	if (RemovedCount == 0) return;
	LogStateValue(true, TEXT("Slot.") + LeavingPlayer->GetPlayerName(), INDEX_NONE);
	OnPlayerSelectionUpdated.Broadcast(PlayerSelectionArray);
}

bool AMGameState::IsSlotTaken(uint8 SlotID) const {
	/** Returns true if a player already holds the slot. */
	for (const FPlayerSelection& PlayerSelection: PlayerSelectionArray) {
		if (PlayerSelection.GetSlot() == SlotID) return true;
		
	}
	return false;
}

void AMGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
	/** Replicates the slot selections and the start countdown to all clients. */
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMGameState, PlayerSelectionArray);
	DOREPLIFETIME(AMGameState, StartCountdown);
	DOREPLIFETIME(AMGameState, TeamScores);
	DOREPLIFETIME(AMGameState, MatchEndServerTime);
	DOREPLIFETIME(AMGameState, bMatchOver);
	DOREPLIFETIME(AMGameState, WinningTeam);
}

AMGameState::AMGameState() {
	/** Starts both teams with zero points. */
	TeamScores.Init(0, 2);
	LoggedTeamScores.Init(0, 2);
}

void AMGameState::StartMatch(float Duration) {
	/** Sets the server time when the match ends because of the time limit. Server only. */
	if (!HasAuthority()) return;

	MatchEndServerTime = GetServerWorldTimeSeconds() + Duration;
}

int32 AMGameState::AddTeamScore(uint8 Team) {
	/** Gives the team one point and returns its new score. Server only. */
	if (!HasAuthority() || !TeamScores.IsValidIndex(Team)) return 0;

	++TeamScores[Team];
	LogStateValue(true, FString::Printf(TEXT("Score.Team%d"), Team), TeamScores[Team]);
	return TeamScores[Team];
}

void AMGameState::EndMatch(int32 InWinningTeam) {
	/** Marks the match as over with the given winner, or INDEX_NONE for a draw. Server only. */
	if (!HasAuthority()) return;

	bMatchOver = true;
	WinningTeam = InWinningTeam;
	LogStateValue(true, TEXT("MatchOver"), WinningTeam);
}

void AMGameState::OnRep_MatchOver() {
	/** Announces the end of the match with the winning team on clients. */
	if (!bMatchOver) return;
	LogStateValue(false, TEXT("MatchOver"), WinningTeam);
	OnMatchOver.Broadcast(WinningTeam);
}

void AMGameState::OnRep_TeamScores() {
	/** Logs on a client the score of every team that changed since the last update. */
	for (int32 Team = 0; Team < TeamScores.Num() && Team < LoggedTeamScores.Num(); Team++) {
		if (TeamScores[Team] == LoggedTeamScores[Team]) continue;
		LoggedTeamScores[Team] = TeamScores[Team];
		LogStateValue(false, FString::Printf(TEXT("Score.Team%d"), Team), TeamScores[Team]);
	}
}

int32 AMGameState::GetTeamScore(uint8 Team) const {
	/** Returns the points of the team, or zero for an unknown team. */
	return TeamScores.IsValidIndex(Team) ? TeamScores[Team] : 0;
}

const TArray<FPlayerSelection>& AMGameState::GetPlayerSelectionChange() const {
	/** Returns the current slot selections of all players. */
	return PlayerSelectionArray;
}

bool AMGameState::CanStart() const {
	/** Returns true when every player has picked a slot and both teams have players. */
	if (PlayerArray.Num() == 0 || PlayerSelectionArray.Num() != PlayerArray.Num()) return false;
	return HasPlayersInBothTeams(PlayerSelectionArray);
}

bool AMGameState::HasPlayersInBothTeams(const TArray<FPlayerSelection>& Selections) {
	/** Returns true when both teams have at least one player in the given slot selections. */
	bool bTeamHasPlayers[2] = {false, false};
	for (const FPlayerSelection& PlayerSelection : Selections) {
		const uint8 Team = UMTeamStatics::GetTeamForSlot(PlayerSelection.GetSlot());
		if (Team < 2) bTeamHasPlayers[Team] = true;
		if (bTeamHasPlayers[0] && bTeamHasPlayers[1]) return true;
	}
	return false;
}

void AMGameState::SetStartCountdown(int32 NewValue) {
	/** Sets the seconds left before the match starts, or -1 when there is no countdown. Server only. */
	if (!HasAuthority() || StartCountdown == NewValue) return;

	StartCountdown = NewValue;
	OnStartCountdownUpdated.Broadcast(NewValue);
}

void AMGameState::OnRep_PlayerSelectionArray(){
	/** Logs the slot changes and passes the new selections to the lobby widget on clients. */
	LogReceivedSelections();
	OnPlayerSelectionUpdated.Broadcast(PlayerSelectionArray);
}

void AMGameState::OnRep_StartCountdown() {
	/** Passes the new countdown value to the lobby widget on clients. */
	OnStartCountdownUpdated.Broadcast(StartCountdown);
}

void AMGameState::LogReceivedSelections() {
	/** Logs on a client every slot that changed or was freed (-1) since the previous update. */
	TMap<FString, int32> Slots;
	for (const FPlayerSelection& PlayerSelection : PlayerSelectionArray)
		Slots.Add(PlayerSelection.GetPlayerNickname(), PlayerSelection.GetSlot());

	for (const TPair<FString, int32>& Slot : Slots) {
		const int32* LoggedSlot = LoggedSlots.Find(Slot.Key);
		if (!LoggedSlot || *LoggedSlot != Slot.Value)
			LogStateValue(false, TEXT("Slot.") + Slot.Key, Slot.Value, !bReceivedSelections);
	}
	for (const TPair<FString, int32>& LoggedSlot : LoggedSlots) {
		if (!Slots.Contains(LoggedSlot.Key)) LogStateValue(false, TEXT("Slot.") + LoggedSlot.Key, INDEX_NONE);
	}
	LoggedSlots = MoveTemp(Slots);
	bReceivedSelections = true;
}
