#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TDDariusFigure.generated.h"

class UTDCombatComponent;
class UNiagaraSystem;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class SIMPLETD_API ATDDariusFigure final : public AActor
{
	GENERATED_BODY()

public:
	ATDDariusFigure();
	static void Install(UTDCombatComponent& Tower);
	void Tick(float DeltaSeconds) override;
	void EndPlay(const EEndPlayReason::Type Reason) override;
	FString Describe() const;

private:
	void Reset();
	void TrackUnit(UTDCombatComponent* Unit);
	void TrackReplica(AActor* Actor);
	FDelegateHandle ReplicaSpawned;
	void StartMotion(FName Motion, FVector Aim);
	void OnKnockup(AActor* Target, FVector End);
	void PlayCue(const struct FGameplayCueParameters& Cue);
	void OnHit(FVector Point, bool bExecute);
	void OnSweepHealed();
	void UpdateStatus();
	void DrawEffects(float Swing);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Hero;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> FX;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Crests;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Vinyl;
	UPROPERTY()
	TObjectPtr<UNiagaraSystem> Burst;

	TWeakObjectPtr<UTDCombatComponent> Source;
	struct FMarkTarget
	{
		TWeakObjectPtr<UTDCombatComponent> Unit;
		double LastPulse = -1.;
	};
	TArray<FMarkTarget> Enemies;
	struct FStrike
	{
		FVector Point;
		double Time;
		bool bExecute;
		bool bFinish;
		bool bSiphon;
	};
	struct FLink
	{
		TWeakObjectPtr<AActor> Target;
		FVector Start;
		FVector End;
		double Time;
	};
	struct FSample
	{
		FVector Edge;
		FVector Hook;
		double Time;
	};
	TArray<FStrike> Hits;
	TArray<FLink> Links;
	TArray<FSample> Trail;
	FName Active;
	FVector Forward = FVector::ForwardVector;
	float Radius = 0.f;
	float ApprehendRadius = 0.f;
	double StartTime = 0.;
	bool bSweepHealed = false;
	bool bRage = false;
	bool bArmed = false;
	int32 Played = 0;
};
