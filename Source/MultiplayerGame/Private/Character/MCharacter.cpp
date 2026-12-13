// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/MCharacter.h"
#include "Character/MCharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Player/MPlayerState.h"
#include "Player/MPlayerController.h"
#include "Framework/MGameMode.h"
#include "Framework/MGameState.h"
#include "Widgets/HealthBarWidget.h"
#include "MLogCategories.h"

AMCharacter::AMCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UMCharacterMovementComponent>(
		ACharacter::CharacterMovementComponentName)){
	/** Uses the logging movement component, enables ticking and adds the health bar above the head. */
	PrimaryActorTick.bCanEverTick = true;
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HealthBarComponent = CreateDefaultSubobject<UWidgetComponent>("Health Bar");
	HealthBarComponent->SetupAttachment(GetRootComponent());
	HealthBarComponent->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBarComponent->SetDrawSize(FVector2D(120.f, 12.f));
	HealthBarComponent->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
}

void AMCharacter::BeginPlay(){
	/** Starts with full health on the server and shows the current health on every machine. */
	Super::BeginPlay();

	if (HasAuthority()) Health = MaxHealth;
	UpdateHealthBar();
}

void AMCharacter::Tick(float DeltaSeconds){
	/** Records the position on the server every frame for lag compensation. */
	Super::Tick(DeltaSeconds);
	if (HasAuthority()) RecordLocation();
}

void AMCharacter::RecordLocation(){
	/** Adds the current server position to the history and drops samples older than the longest allowed rewind. */
	const double Now = GetWorld()->GetTimeSeconds();
	LocationHistory.Add({Now, GetActorLocation()});
	const int32 FirstKept = LocationHistory.IndexOfByPredicate([&](const FMLocationSample& Sample){
		return Sample.Time >= Now - MaxRewindTime - 0.1;
	});
	if (FirstKept > 0) LocationHistory.RemoveAt(0, FirstKept);
}

FVector AMCharacter::GetLocationAtTime(double Time) const{
	/** Returns the position at the given server time, interpolated between the recorded samples. */
	if (LocationHistory.IsEmpty() || Time >= LocationHistory.Last().Time) return GetActorLocation();
	if (Time <= LocationHistory[0].Time) return LocationHistory[0].Location;

	for (int32 Index = LocationHistory.Num() - 1; Index > 0; Index--){
		const FMLocationSample& Before = LocationHistory[Index - 1];
		const FMLocationSample& After = LocationHistory[Index];
		if (Time < Before.Time) continue;
		const double Alpha = After.Time > Before.Time ? (Time - Before.Time) / (After.Time - Before.Time) : 1.0;
		return FMath::Lerp(Before.Location, After.Location, Alpha);
	}
	return LocationHistory[0].Location;
}

void AMCharacter::PossessedBy(AController* NewController){
	/** Takes the team chosen in the lobby from the player state of the new controller. Server only. */
	Super::PossessedBy(NewController);

	if (const AMPlayerState* MPlayerState = NewController->GetPlayerState<AMPlayerState>() ){
		SetGenericTeamId(MPlayerState->GetTeamID());
	}
	UE_LOG(LogMTeam, Log, TEXT("[Server] %s is in team %d (%s)"), *GetOwnerName(), TeamID.GetId(), *GetName());
}

void AMCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
	/** Replicates the team so that clients know which characters are enemies, and the health for the health bars. */
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMCharacter, TeamID);
	DOREPLIFETIME(AMCharacter, Health);
	DOREPLIFETIME(AMCharacter, LastHitDirection);
}

float AMCharacter::TakeDamage(
	float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser){
	/** Reduces the health on the server and remembers the hit direction; clients get both by replication. */
	const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || IsDead() || AppliedDamage <= 0.f) return 0.f;

	if (DamageCauser) LastHitDirection = (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D();
	Health = FMath::Clamp(Health - AppliedDamage, 0.f, MaxHealth);
	UpdateHealthBar();
	LogStateValue(true, TEXT("Health.") + GetOwnerName(), FMath::RoundToInt(Health));

	UE_LOG(LogMCombat, Log, TEXT("[Server] %s has %.0f/%.0f health"), *GetOwnerName(), Health, MaxHealth);
	if (IsDead()){
		UE_LOG(LogMCombat, Log, TEXT("[Server] %s died"), *GetOwnerName());
		HandleDeath();
		if (AMGameMode* GameMode = GetWorld()->GetAuthGameMode<AMGameMode>())
			GameMode->CharacterKilled(this, EventInstigator);
	}
	else{
		Multicast_PlayHitReact(GetHitDirection(DamageCauser));
	}

	return AppliedDamage;
}

void AMCharacter::OnRep_Health(){
	/** Updates the health bar on a client, logs the received value and handles the death. */
	UpdateHealthBar();
	LogStateValue(false, TEXT("Health.") + GetOwnerName(), FMath::RoundToInt(Health));
	if (IsDead()) HandleDeath();
}

bool AMCharacter::IsDead() const{
	/** Returns true when the health has dropped to zero. */
	return Health <= 0.f;
}

void AMCharacter::HandleDeath(){
	/** Stops movement and input and turns the body into a ragdoll; only visual, skipped on a dedicated server. */
	if (bDeathHandled) return;
	bDeathHandled = true;

	GetCharacterMovement()->DisableMovement();
	if (APlayerController* PlayerController = GetController<APlayerController>()){
		if (PlayerController->IsLocalController()) DisableInput(PlayerController);
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthBarComponent->SetVisibility(false);

	if (GetNetMode() != NM_DedicatedServer){
		GetMesh()->bPauseAnims = true;
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
		GetMesh()->AddImpulseToAllBodiesBelow(LastHitDirection * DeathImpulseStrength, NAME_None, true);
	}
}

void AMCharacter::UpdateHealthBar(){
	/** Shows the current share of health in the bar; there is no widget on a dedicated server. */
	if (UHealthBarWidget* HealthBarWidget = Cast<UHealthBarWidget>(HealthBarComponent->GetUserWidgetObject())){
		HealthBarWidget->SetHealthPercent(MaxHealth > 0.f ? Health / MaxHealth : 0.f);
	}
}

void AMCharacter::SetGenericTeamId(const FGenericTeamId& NewTeamID){
	/** Sets the team of the character; called on possess by a player or an AI controller. */
	TeamID = NewTeamID;
}

void AMCharacter::OnRep_PlayerState(){
	/** Logs the team on a client once the player state with the player name has arrived. */
	Super::OnRep_PlayerState();
	LogReceivedTeam();
}

void AMCharacter::OnRep_TeamID(){
	/** Logs the team received from the server on a client and gives the character the look of its team. */
	LogReceivedTeam();
	ApplyTeamMesh();
}

void AMCharacter::ApplyTeamMesh(){
	/** Sets the mesh of the character's team; only visual, skipped on a dedicated server. */
	if (GetNetMode() == NM_DedicatedServer || !TeamMeshes.IsValidIndex(TeamID.GetId())) return;

	USkeletalMesh* TeamMesh = TeamMeshes[TeamID.GetId()];
	if (TeamMesh && GetMesh()->GetSkeletalMeshAsset() != TeamMesh) GetMesh()->SetSkeletalMeshAsset(TeamMesh);
}

void AMCharacter::LogReceivedTeam(){
	/** Logs the team once both the team and the player name are known, and only when the team changes. */
	if (!GetPlayerState() || TeamID == FGenericTeamId::NoTeam || TeamID == LoggedTeamID) return;

	LoggedTeamID = TeamID;
	const TCHAR* Ownership = GetLocalRole() == ROLE_AutonomousProxy ? TEXT("own") : TEXT("remote");
	UE_LOG(LogMTeam, Log, TEXT(
		"[Client] %s is in team %d (%s, %s)"), *GetOwnerName(), TeamID.GetId(), *GetName(), Ownership);
}

FString AMCharacter::GetOwnerName() const{
	/** Returns the name of the player or bot that controls the character. */
	const APlayerState* OwnerPlayerState = GetPlayerState();
	return OwnerPlayerState ? OwnerPlayerState->GetPlayerName() : TEXT("uncontrolled character");
}

FGenericTeamId AMCharacter::GetGenericTeamId() const{
	/** Returns the team of the character used by AI perception. */
	return TeamID;
}

void AMCharacter::RequestAttack(){
	/** Plays the attack at once on the owning client (prediction) and asks the server to resolve the hit. */
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsDead() || !IsAttackReady(Now)) return;

	LastAttackTime = Now;
	PlayMontage(AttackMontage);

	if (HasAuthority()) PerformAttack(Now);
	else if (const AMPlayerController* PlayerController = GetController<AMPlayerController>()) {
		AttackRequestSentTime = FPlatformTime::Seconds();
		Server_Attack(PlayerController->GetSeenServerTime());
	}

}

void AMCharacter::Server_Attack_Implementation(double ClientServerTime){
	/** Validates a client attack (match, death, time, cooldown) and resolves it at the time the client saw. */
	const AMGameState* MGameState = GetWorld()->GetGameState<AMGameState>();
	if (MGameState && MGameState->IsMatchOver()){
		UE_LOG(LogMCombat, Warning, TEXT("[Server] Rejected attack from %s: match is over"), *GetOwnerName());
		return;
	}
	if (IsDead()){
		UE_LOG(LogMCombat, Warning, TEXT("[Server] Rejected attack from %s: character is dead"), *GetOwnerName());
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (ClientServerTime > Now + MaxClientTimeAhead){
		UE_LOG(LogMCombat, Warning, TEXT("[Server] Rejected attack from %s: time is in the future (%.2fs ahead)"),
			*GetOwnerName(), ClientServerTime - Now);
		return;
	}
	const double AttackTime = FMath::Max(ClientServerTime, Now - MaxRewindTime);
	if (!IsAttackReady(AttackTime, AttackCooldownTolerance)){
		UE_LOG(LogMCombat, Warning, TEXT("[Server] Rejected attack from %s: cooldown not finished (%.2fs left)"),
			*GetOwnerName(), AttackCooldown - (AttackTime - LastAttackTime));
		return;
	}

	LastAttackTime = AttackTime;
	PerformAttack(AttackTime);
}

void AMCharacter::Server_ReportHealth_Implementation(float ClientHealth){
	/** Rejects health sent by a client (only CheatSetHealth does it); health is owned by the server. */
	UE_LOG(LogMCombat, Warning,
		TEXT("[Server] Rejected health change from %s: client reported %.0f, server value %.0f"), *GetOwnerName(),
		ClientHealth, Health);
}

void AMCharacter::Multicast_PlayAttack_Implementation(){
	/** Plays the attack on other machines; on the attacker's client logs the server response time. */
	if (IsLocallyControlled()) {
		if (!HasAuthority() && AttackRequestSentTime > 0.0) {
			UE_LOG(LogMPerf, Log, TEXT("[Client] Perf response_ms=%.1f"),
				(FPlatformTime::Seconds() - AttackRequestSentTime) * 1000.0);
			AttackRequestSentTime = 0.0;
		}
		return;
	}
	PlayMontage(AttackMontage);
}

void AMCharacter::Multicast_PlayHitReact_Implementation(EHitDirection Direction){
	/** Plays the hit reaction for the given side on all machines, since only the server knows about the hit. */
	if (UAnimMontage* const* Montage = HitReactMontages.Find(Direction)) PlayMontage(*Montage);
}

EHitDirection AMCharacter::GetHitDirection(const AActor* DamageCauser) const{
	/** Returns the side of the character the attacker stands on. */
	if (!DamageCauser) return EHitDirection::Front;

	const FVector ToCauser = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float ForwardDot = FVector::DotProduct(GetActorForwardVector(), ToCauser);
	const float RightDot = FVector::DotProduct(GetActorRightVector(), ToCauser);

	if (FMath::Abs(ForwardDot) >= FMath::Abs(RightDot))
		return ForwardDot >= 0.f ? EHitDirection::Front : EHitDirection::Back;
	return RightDot >= 0.f ? EHitDirection::Right : EHitDirection::Left;
}

bool AMCharacter::IsAttackReady(double Time, float Tolerance) const{
	/** Returns true when the cooldown has passed by the given time, minus the tolerance. */
	return Time - LastAttackTime >= AttackCooldown - Tolerance;
}

void AMCharacter::PerformAttack(double HitTime){
	/** Damages every enemy that was in front of the character at the given server time. Server only. */
	Multicast_PlayAttack();
	const float RewindMs = (GetWorld()->GetTimeSeconds() - HitTime) * 1000.f;

	const APlayerState* OwnerPlayerState = GetPlayerState();
	const float Damage = OwnerPlayerState && OwnerPlayerState->IsABot() 
		? AttackDamage * BotDamageMultiplier
		: AttackDamage;

	const TArray<AMCharacter*> Targets = FindEnemiesInAttackRange(HitTime);
	for (AMCharacter* Target : Targets){
		UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, UDamageType::StaticClass());
		UE_LOG(LogMCombat, Log, TEXT("[Server] %s hit %s for %.0f damage (rewound %.0f ms)"), *GetOwnerName(),
			*Target->GetOwnerName(), Damage, RewindMs);
	}

	if (Targets.IsEmpty()){
		UE_LOG(LogMCombat, Log, TEXT("[Server] %s attacked and missed (rewound %.0f ms)"), *GetOwnerName(), RewindMs);
	}
}

TArray<AMCharacter*> AMCharacter::FindEnemiesInAttackRange(double HitTime) const{
	/** Returns living enemies touched by the attack, using their positions at the given server time. */
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * AttackRange;

	TArray<AMCharacter*> Enemies;
	for (AMCharacter* Target : TActorRange<AMCharacter>(GetWorld())){
		if (Target == this || Target->IsDead() || Target->GetGenericTeamId() == TeamID) continue;

		const FVector TargetLocation = Target->GetLocationAtTime(HitTime);
		const FVector Offset = TargetLocation - FMath::ClosestPointOnSegment(TargetLocation, Start, End);
		const UCapsuleComponent* Capsule = Target->GetCapsuleComponent();
		const bool bTouches = Offset.Size2D() <= AttackRadius + Capsule->GetScaledCapsuleRadius()
			&& FMath::Abs(Offset.Z) <= AttackRadius + Capsule->GetScaledCapsuleHalfHeight();
		if (bTouches) Enemies.Add(Target);
	}
	return Enemies;
}

void AMCharacter::PlayMontage(UAnimMontage* Montage){
	/** Plays the given montage on the character mesh; skipped on a dedicated server where nobody sees it. */
	if (GetNetMode() == NM_DedicatedServer) return;

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance && Montage) AnimInstance->Montage_Play(Montage);
}
