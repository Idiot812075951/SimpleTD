#pragma once

#include "Combat/TDAbility.h"
#include "TDAbilityExamples.generated.h"

UCLASS()
class SIMPLETD_API UTDGA_Siphon : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Siphon();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Finisher : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Finisher();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Brand : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Brand();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Arc : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Arc();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Displacement : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Displacement();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Return : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Return();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};
