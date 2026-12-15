#pragma once

#include "AbilitySystemInterface.h"
#include "GameplayCueInterface.h"
#include "Combat/TDCombatTypes.h"
#include "GameFramework/Pawn.h"
#include "TDDefenseTower.generated.h"

class UGameplayAbility;

UENUM()
enum class ETDStatGroup : uint8
{
	Physical, Magic, General, Defense, Count
};

USTRUCT()
struct SIMPLETD_API FTDUpgradeRule
{
	GENERATED_BODY()

	UPROPERTY()
	ETDStat Stat = ETDStat::MaxHealth;

	UPROPERTY()
	ETDStatGroup Group = ETDStatGroup::General;

	UPROPERTY()
	FString Label;

	UPROPERTY()
	int32 Limit = 5;

	UPROPERTY()
	float Amount = 10.f;

	UPROPERTY()
	int32 Cost = 10;
};

USTRUCT(BlueprintType)
struct SIMPLETD_API FTDGrantedSkill
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<UGameplayAbility> Ability;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1"))
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAutomatic = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Guide")
	FText DisplayName;

	// Named arguments read the granted ability's defaults at its current rank.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Guide", meta=(MultiLine=true))
	FText Description;
};

UCLASS(Config=Game, Blueprintable)
class SIMPLETD_API ATDDefenseTower : public APawn, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()

public:
	ATDDefenseTower();
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UTDCombatComponent* GetCombat() const { return Combat; }
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_Controller() override;
	virtual void OnRep_ReplicatedMovement() override;
	const TArray<FTDGrantedSkill>& GetLoadout() const { return HeroAbilities; }
	const FText& GetHeroName() const { return HeroName; }
	UTexture2D* GetPortrait(bool bEmpowered) const { return bEmpowered && PassivePortrait ? PassivePortrait.Get() : Portrait.Get(); }
	const TArray<TObjectPtr<UTexture2D>>& GetSkillIcons() const { return SkillIcons; }
	bool HasSkill(TSubclassOf<UGameplayAbility> Parent) const;
	float SkillRange(FName Slot) const;
	void GrantLoadout(UTDCombatComponent& Unit, bool bAuto) const;
	int32 GetGold() const { return Gold; }
	int32 GetKills() const { return Kills; }
	float Value(int32 Index) const;
	bool IsAutomatic() const;
	FGameplayTag GetPassiveStatus() const { return PassiveStatus; }
	static bool IsPercent(ETDStat Stat);
	const FTDUpgradeRule* Rule(int32 Index) const;
	const TArray<FTDUpgradeRule>& GetUpgradeRules() const { return Upgrades; }
	int32 Level(int32 Index) const;
	bool CanBuy(int32 Index) const;
	void CreditKill();

	UFUNCTION(Server, Reliable)
	void Buy(int32 Index);

	UFUNCTION(Server, Reliable)
	void Command(FName Action);

	UFUNCTION(Server, Reliable)
	void ToggleAutomatic(FName Slot);

	FSimpleMulticastDelegate OnRunChanged;
	TOptional<ETDInputResult> FeedbackFor(FName Slot) const
	{
		return Slot == FeedbackSlot ? TOptional<ETDInputResult>(Feedback) : TOptional<ETDInputResult>();
	}

private:
	UFUNCTION()
	void NotifyChanged();

	UFUNCTION(Client, Reliable)
	void ClientManualResult(FName Slot, ETDInputResult Result);
	void ClearFeedback();
	FName FeedbackSlot;
	ETDInputResult Feedback = ETDInputResult::Activated;
	FTimerHandle FeedbackTimer;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Hero;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	TSoftObjectPtr<USkeletalMesh> HeroMesh;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	TSoftClassPtr<UAnimInstance> HeroAnimClass;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	float VisualScale = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	float VisualHeight = 0.f;

	// Mesh import correction. The pawn always aims along local +X.
	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual", meta=(Units="Degrees"))
	float VisualYaw = 0.f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTDCombatComponent> Combat;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Combat")
	TArray<FTDGrantedSkill> HeroAbilities;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Combat")
	TMap<ETDStat, float> StartingStats;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	TArray<TObjectPtr<UTexture2D>> SkillIcons;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	FText HeroName;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	TObjectPtr<UTexture2D> Portrait;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Visual")
	TObjectPtr<UTexture2D> PassivePortrait;

	UPROPERTY(EditDefaultsOnly, Category="Hero|Combat")
	FGameplayTag PassiveStatus;

	UPROPERTY(Config)
	TArray<FTDUpgradeRule> Upgrades;

	UPROPERTY(Config)
	int32 GoldPerKill = 10;

	UPROPERTY(ReplicatedUsing=NotifyChanged)
	TArray<int32> Levels;

	UPROPERTY(ReplicatedUsing=NotifyChanged)
	int32 Gold = 0;

	UPROPERTY(ReplicatedUsing=NotifyChanged)
	int32 Kills = 0;
};
