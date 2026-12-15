#pragma once

#include "Animation/AnimInstance.h"
#include "TDSinevaAnimInstance.generated.h"

class UTDCombatComponent;

// Samples the figure's reactions independently of the server-initiated attack montage.
UCLASS(Transient, Blueprintable)
class SIMPLETD_API UTDSinevaAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUninitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, Category="Sineva")
	TMap<FName, TObjectPtr<UAnimSequence>> Motions;

	UPROPERTY(Transient, BlueprintReadOnly, Category="Sineva")
	TObjectPtr<UAnimSequenceBase> StanceSequence;

	UPROPERTY(Transient, BlueprintReadOnly, Category="Sineva")
	TObjectPtr<UAnimSequenceBase> DisplaySequence;

	UPROPERTY(Transient, BlueprintReadOnly, Category="Sineva")
	float DisplaySeconds = 0.f;

	UPROPERTY(Transient, BlueprintReadOnly, Category="Sineva")
	float DisplayWeight = 0.f;

private:
	TWeakObjectPtr<UTDCombatComponent> Combat;
	FName Motion;
	float Speed = 1.f;
	bool bArmored = false;
	struct FReaction
	{
		FName Clip;
		float Rate;
	};
	TArray<FReaction> Pending;

	void Queue(FName Name, float Rate);
	bool IsResting() const;

	void UpdateStance();
	void PlayCue(const struct FGameplayCueParameters& Cue);
	void Show(FName Name, float Rate, float Start = 0.f);
	void ReturnToStance();
};
