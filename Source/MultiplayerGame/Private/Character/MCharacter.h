// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GenericTeamAgentInterface.h"
#include "MCharacter.generated.h"

UENUM()
enum class EHitDirection : uint8
{
	Front,
	Back,
	Left,
	Right
};

UCLASS()
class AMCharacter : public ACharacter, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AMCharacter();

protected:
	virtual void BeginPlay() override;

public:
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void SetGenericTeamId(const FGenericTeamId& NewTeamID) override;
	virtual FGenericTeamId GetGenericTeamId() const override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	void RequestAttack();

	bool IsDead() const;
	FORCEINLINE float GetAttackRange() const { return AttackRange; }

private:
	friend class UMCheatManager;

	UPROPERTY(VisibleAnywhere, Category = "UI")
	class UWidgetComponent* HealthBarComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float MaxHealth = 100.f;

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float Health = 100.f;

	UFUNCTION()
	void OnRep_Health();

	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float DeathImpulseStrength = 300.f;

	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal LastHitDirection;

	bool bDeathHandled = false;

	void HandleDeath();
	void UpdateHealthBar();

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	class UAnimMontage* AttackMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TMap<EHitDirection, class UAnimMontage*> HitReactMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float AttackDamage = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float BotDamageMultiplier = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float AttackRange = 150.f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float AttackRadius = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float AttackCooldown = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float AttackCooldownTolerance = 0.1f;

	float LastAttackTime = -1000.f;

	UFUNCTION(Server, Reliable)
	void Server_Attack();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayAttack();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHitReact(EHitDirection Direction);

	EHitDirection GetHitDirection(const AActor* DamageCauser) const;

	bool IsAttackReady(float Tolerance = 0.f) const;
	void PerformAttack();
	TArray<AMCharacter*> FindEnemiesInAttackRange() const;
	void PlayMontage(class UAnimMontage* Montage);

	UPROPERTY(ReplicatedUsing = OnRep_TeamID)
	FGenericTeamId TeamID;

	UFUNCTION()
	void OnRep_TeamID();

	UPROPERTY(EditDefaultsOnly, Category = "Team")
	TArray<class USkeletalMesh*> TeamMeshes;

	void ApplyTeamMesh();

	FGenericTeamId LoggedTeamID;
	void LogReceivedTeam();
	FString GetOwnerName() const;
};
