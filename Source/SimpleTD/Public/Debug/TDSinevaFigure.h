#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "TDInputAction.h"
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

	void HandleAction(FName Command);

private:
	int32 View = 0;
};

/** Each PIE client owns its camera from possession onward, including late joins. */
UCLASS(Config=Game)
class SIMPLETD_API ATDSinevaCamera : public APawn
{
	GENERATED_BODY()

public:
	ATDSinevaCamera();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void UnPossessed() override;
	virtual void BeginPlay() override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UInputMappingContext> InputContext;

	FTDInputBindings InputBindings;

	void HandleAction(FName Command);
	TWeakObjectPtr<ATDSinevaFigure> Stage;
};

UCLASS()
class SIMPLETD_API ATDSinevaStageMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATDSinevaStageMode();
};

