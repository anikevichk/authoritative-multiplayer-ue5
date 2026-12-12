#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MCharacterMovementComponent.generated.h"

UCLASS()
class UMCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FMTestAccess;
#endif

public:
	virtual void TickComponent(
		float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	virtual bool ServerCheckClientError(float ClientTimeStamp, float DeltaTime, const FVector& Accel,
		const FVector& ClientWorldLocation, const FVector& RelativeClientLocation,
		UPrimitiveComponent* ClientMovementBase, FName ClientBaseBoneName, uint8 ClientMovementMode) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float CorrectionLogInterval = 1.f;

	int32 PendingCorrections = 0;
	float LargestPendingError = 0.f;
	float LastCorrectionLogTime = -1000.f;

	void RecordCorrection(float Error);
	void LogPendingCorrections();
};
