#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "TDSinevaFigure.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

/** Isolated figurine presentation. All timing and camera animation comes from the art reel. */
UCLASS()
class SIMPLETD_API ATDSinevaFigure : public AActor
{
	GENERATED_BODY()

public:
	ATDSinevaFigure();
	virtual void BeginPlay() override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Plinth;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Figure;

	void ShowFrame(int32 Frame, bool bFreeze);

	void Input(FKey Key);

private:
	int32 View = 0;
};

/** Each PIE client owns its camera from possession onward, including late joins. */
UCLASS()
class SIMPLETD_API ATDSinevaCamera : public APawn
{
	GENERATED_BODY()

public:
	ATDSinevaCamera();
	virtual void BeginPlay() override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void Input(FKey Key);
	TWeakObjectPtr<ATDSinevaFigure> Stage;
};

UCLASS()
class SIMPLETD_API ATDSinevaStageMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATDSinevaStageMode();
};

