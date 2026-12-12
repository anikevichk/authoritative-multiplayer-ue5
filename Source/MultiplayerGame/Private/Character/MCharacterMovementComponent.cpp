#include "Character/MCharacterMovementComponent.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "MLogCategories.h"

bool UMCharacterMovementComponent::ServerCheckClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel,
	const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, UPrimitiveComponent* ClientMovementBase,
	FName ClientBaseBoneName, uint8 ClientMovementMode){
	/** Counts the corrections the engine sends for client moves. Server only. */
	const bool bNeedsCorrection = Super::ServerCheckClientError(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation,
		RelativeClientLocation, ClientMovementBase, ClientBaseBoneName, ClientMovementMode);
	if (!bNeedsCorrection || !UpdatedComponent) return bNeedsCorrection;

	RecordCorrection(FVector::Dist(ClientWorldLocation, UpdatedComponent->GetComponentLocation()));
	return bNeedsCorrection;
}

void UMCharacterMovementComponent::RecordCorrection(float Error){
	/** Counts one correction and logs the collected ones once the log interval has passed. */
	PendingCorrections++;
	LargestPendingError = FMath::Max(LargestPendingError, Error);
	if (GetWorld()->GetTimeSeconds() - LastCorrectionLogTime >= CorrectionLogInterval){
		LogPendingCorrections();
	}
}

void UMCharacterMovementComponent::TickComponent(
	float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction){
	/** Logs the collected corrections once per interval, so a burst becomes one line. */
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (PendingCorrections > 0 && GetWorld()->GetTimeSeconds() - LastCorrectionLogTime >= CorrectionLogInterval){
		LogPendingCorrections();
	}
}

void UMCharacterMovementComponent::LogPendingCorrections(){
	/** Logs the number of corrections and the largest error between client and server positions. */
	const APlayerState* OwnerPlayerState = PawnOwner ? PawnOwner->GetPlayerState() : nullptr;
	const FString OwnerName = OwnerPlayerState ? OwnerPlayerState->GetPlayerName() : GetNameSafe(PawnOwner);
	UE_LOG(LogMGame, Warning, TEXT("[Server] Corrected the position of %s %d time(s), largest error %.0f cm"),
		*OwnerName, PendingCorrections, LargestPendingError);

	PendingCorrections = 0;
	LargestPendingError = 0.f;
	LastCorrectionLogTime = GetWorld()->GetTimeSeconds();
}
