#pragma once

#include "GameplayEffect.h"
#include "Combat/TDCombatTypes.h"
#include "TDEffects.generated.h"

namespace TDStatus
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Bleed);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BloodRage);
}

UCLASS()
class SIMPLETD_API UTDGE_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Damage();
};

UCLASS()
class SIMPLETD_API UTDGE_Heal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Heal();
};

UCLASS(Blueprintable)
class SIMPLETD_API UTDGE_Bleed : public UTDGE_Damage
{
	GENERATED_BODY()

public:
	UTDGE_Bleed();
};

UCLASS()
class SIMPLETD_API UTDGE_Burn : public UTDGE_Damage
{
	GENERATED_BODY()

public:
	UTDGE_Burn();
};

UCLASS()
class SIMPLETD_API UTDGE_Duration : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Duration();
};

UCLASS()
class SIMPLETD_API UTDGE_Cooldown : public UTDGE_Duration
{
	GENERATED_BODY()
};

UCLASS()
class SIMPLETD_API UTDGE_BloodRage : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_BloodRage();
	static bool CanTriggerFrom(ETDUnitRank Rank);
};

UCLASS()
class SIMPLETD_API UTDGE_Slow : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_Slow();
};

UCLASS()
class SIMPLETD_API UTDGE_AttackSpeed : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_AttackSpeed();
};

UCLASS()
class SIMPLETD_API UTDGE_ArmorMultiplier : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_ArmorMultiplier();
};

UCLASS()
class SIMPLETD_API UTDGE_Charge : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_Charge();
};

UCLASS()
class SIMPLETD_API UTDGE_Stagger : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_Stagger();
};

UCLASS()
class SIMPLETD_API UTDGE_Mark : public UTDGE_Duration
{
	GENERATED_BODY()

public:
	UTDGE_Mark();
};

UCLASS()
class SIMPLETD_API UTDGE_PeriodicImmunity : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_PeriodicImmunity();
};

UCLASS()
class SIMPLETD_API UTDGE_Penetration : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Penetration();
};

UCLASS()
class SIMPLETD_API UTDGE_Pierce : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Pierce();
};

UCLASS()
class SIMPLETD_API UTDGE_Ring : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Ring();
};

UCLASS()
class SIMPLETD_API UTDGE_Shred : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Shred();
};

UCLASS()
class SIMPLETD_API UTDGE_Shared : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Shared();
};

UCLASS()
class SIMPLETD_API UTDGE_Independent : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UTDGE_Independent();
};
