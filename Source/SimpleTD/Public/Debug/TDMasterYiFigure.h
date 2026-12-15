#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TDInputAction.h"
#include "TDMasterYiFigure.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class USkeletalMesh;
class UAnimInstance;

class UAnimSequence;
class UUserWidget;
class USkeletalMeshComponent;

/** Stationary figure with its own animation library. Demo input is opt-in per placed instance. */
UCLASS(Blueprintable, Config=Game)
class SIMPLETD_API ATDMasterYiFigure : public AActor
{
	GENERATED_BODY()

public:
	ATDMasterYiFigure();
	virtual void PostRegisterAllComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	UFUNCTION(BlueprintCallable, Category="Animation")
	bool PlayMotion(FName Motion, float Rate = 1.f);

	bool Preview(FName Command);
	FString Describe() const;

	UPROPERTY(EditDefaultsOnly, Category="Figure")
	TObjectPtr<UStaticMesh> Plinth;

	UPROPERTY(EditDefaultsOnly, Category="Figure")
	TObjectPtr<USkeletalMesh> Figure;

	UPROPERTY(EditDefaultsOnly, Category="Figure")
	TObjectPtr<USkeletalMesh> Effects;

	UPROPERTY(EditDefaultsOnly, Category="Figure")
	TSubclassOf<UAnimInstance> AnimClass;

	UPROPERTY(EditDefaultsOnly, Category="Figure")
	TMap<FName, TObjectPtr<UAnimSequence>> Actions;

	UPROPERTY(EditInstanceOnly, Category="Preview")
	TSubclassOf<UUserWidget> PreviewOverlay;

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UInputMappingContext> InputContext;

	FTDInputBindings InputBindings;

	void ApplyFigure();
	void StartPreview();
	void HandleAction(FName Command) { Preview(Command); }
	void NextMotion();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Hero;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Aura;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> Overlay;

	FTimerHandle PreviewTimer;
	int32 Playlist = INDEX_NONE;
	bool bOverhead = false;
};
