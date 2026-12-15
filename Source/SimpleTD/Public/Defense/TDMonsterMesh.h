#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "TDMonsterMesh.generated.h"

class ATDCubeEnemy;
class UAnimSequence;

/** Local presentation for an authoritative or replicated defense enemy. */
UCLASS()
class SIMPLETD_API UTDMonsterMesh final : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	static void Install(ATDCubeEnemy& Enemy);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool LoadFigure(const ATDCubeEnemy& Enemy);
	void UpdateMotion(const ATDCubeEnemy& Enemy);
	void SetFallPose(float Amount);
	FQuat StandingRotation = FQuat::Identity;
	FVector StandingOffset = FVector::ZeroVector;
	bool bFallen = false;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Move;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Attack;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Hit;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Airborne;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Stun;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Land;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Death;
};
