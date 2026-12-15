#pragma once

#include "ProceduralMeshComponent.h"
#include "TDSinevaFX.generated.h"

class ATDDefenseTower;
class ATDCubeEnemy;
struct FGameplayCueParameters;
namespace TDVisual { struct FInk; }

// Transient, local presentation. GAS decides which enemies are hooked and when a grenade lands.
UCLASS(Transient)
class UTDSinevaFX : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UTDSinevaFX(const FObjectInitializer& Initializer);
	static void Install(ATDDefenseTower& Tower);
	static void Observe(ATDCubeEnemy& Enemy);

private:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	void OnCue(const FGameplayCueParameters& Cue);

	enum class EShape : uint8 { Throw, Burst, Cable, Bash, Down };
	struct FTrace
	{
		EShape Shape;
		double Start;
		float Duration;
		FVector Center;
		float Radius;
		TWeakObjectPtr<AActor> Target;
	};

	void DrawTrace(TDVisual::FInk& Ink, const FTrace& Trace, float Progress) const;
	TArray<FTrace> Traces;
};
