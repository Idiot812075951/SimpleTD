#include "TDSinevaFX.h"

#include "Combat/TDCombatComponent.h"
#include "Defense/TDCombatInk.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Hero/TDHeroSkills.h"
#include "Hero/TDSinevaAbilities.h"
#include "Materials/MaterialInterface.h"

UTDSinevaFX::UTDSinevaFX(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	SetAbsolute(true, true, true);
}

void UTDSinevaFX::Install(ATDDefenseTower& Tower)
{
	if (Tower.GetNetMode() == NM_DedicatedServer || Tower.FindComponentByClass<UTDSinevaFX>() ||
		!Tower.HasSkill(UTDGA_BladeGrenade::StaticClass()))
	{
		return;
	}
	auto* FX = NewObject<UTDSinevaFX>(&Tower);
	FX->SetupAttachment(Tower.GetRootComponent());
	FX->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Darius/M_DariusArc.M_DariusArc")));
	FX->RegisterComponent();
	Tower.GetCombat()->OnCue.AddUObject(FX, &ThisClass::OnCue);
}

void UTDSinevaFX::EndPlay(const EEndPlayReason::Type Reason)
{
	CastChecked<ATDDefenseTower>(GetOwner())->GetCombat()->OnCue.RemoveAll(this);
	Super::EndPlay(Reason);
}

void UTDSinevaFX::Observe(ATDCubeEnemy& Enemy)
{
	Enemy.GetCombat()->OnCue.AddWeakLambda(&Enemy, [&Enemy](const FGameplayCueParameters& Cue)
	{
		const bool bCable = Cue.OriginalTag == TDSineva::GrappleCable;
		if ((!bCable && Cue.OriginalTag != TDSineva::KnockdownCue) || !Cue.Instigator.IsValid())
		{
			return;
		}
		if (auto* FX = Cue.Instigator->FindComponentByClass<UTDSinevaFX>())
		{
			const EShape Shape = bCable ? EShape::Cable : EShape::Down;
			FX->Traces.RemoveAllSwap([&Enemy, Shape](const FTrace& Trace)
			{
				return Trace.Target.Get() == &Enemy && Trace.Shape == Shape;
			});
			FX->Traces.Add(FTrace{Shape, Enemy.GetWorld()->GetTimeSeconds(), Cue.RawMagnitude, Enemy.GetActorLocation(), 0.f, &Enemy});
			FX->SetComponentTickEnabled(true);
		}
	});
}

void UTDSinevaFX::OnCue(const FGameplayCueParameters& Cue)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FGameplayTag Tag = Cue.OriginalTag;
	if (Tag == TDKit::CueQ && Cue.RawMagnitude > 0.f)
	{
		Traces.Add(FTrace{EShape::Throw, Now, Cue.RawMagnitude, Cue.Location, 0.f, nullptr});
	}
	else if (Tag == TDSineva::GrenadeBurst)
	{
		Traces.RemoveAll([](const FTrace& Trace) { return Trace.Shape == EShape::Throw; });
		Traces.Add(FTrace{EShape::Burst, Now, 1.25f, Cue.Location, Cue.RawMagnitude, nullptr});
	}
	else if ((Tag == TDSineva::BashCue || Tag == TDSineva::CounterCue || Tag == TDSineva::GrappleBashCue)
		&& Cue.RawMagnitude > 0.f)
	{
		const float Range = CastChecked<ATDDefenseTower>(GetOwner())->SkillRange(TEXT("E"));
		Traces.Add(FTrace{EShape::Bash, Now, .72f, Cue.Location, Range, nullptr});
	}
	else
	{
		return;
	}
	SetComponentTickEnabled(true);
}

void UTDSinevaFX::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	const double Now = GetWorld()->GetTimeSeconds();
	Traces.RemoveAllSwap([Now](const FTrace& Trace)
	{
		if (Trace.Shape == EShape::Down || Trace.Shape == EShape::Cable)
		{
			const auto* Victim = Cast<ATDCubeEnemy>(Trace.Target.Get());
			if (!Victim || !Victim->GetCombat()->IsAlive())
			{
				return true;
			}
		}
		return Now - Trace.Start >= Trace.Duration;
	});
	if (Traces.IsEmpty())
	{
		ClearAllMeshSections();
		SetComponentTickEnabled(false);
		return;
	}
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Eye;
	FRotator Camera;
	PC->GetPlayerViewPoint(Eye, Camera);
	TDVisual::FInk Ink;
	Ink.Right = Camera.RotateVector(FVector::RightVector);
	Ink.Up = Camera.RotateVector(FVector::UpVector);
	Ink.View = Camera.Vector();
	for (const FTrace& Trace : Traces)
	{
		DrawTrace(Ink, Trace, (Now - Trace.Start) / Trace.Duration);
	}
	CreateMeshSection_LinearColor(0, Ink.Points, Ink.Triangles, {}, {}, Ink.Colors, {}, false, false);
}

void UTDSinevaFX::DrawTrace(TDVisual::FInk& Ink, const FTrace& Trace, float T) const
{
	const FVector Z = FVector::UpVector;
	const FVector Hand = GetOwner()->GetActorLocation() + Z * 100. + GetOwner()->GetActorForwardVector() * 36.;
	const FLinearColor Teal(.015f, .91f, .81f);
	const FLinearColor Ice(.58f, .96f, 1.f);
	const FLinearColor Fire(1.f, .24f, .012f);
	const FLinearColor Gold(1.f, .82f, .24f);
	const float Fade = 1.f - T * T;
	if (Trace.Shape == EShape::Down)
	{
		const auto* Enemy = CastChecked<ATDCubeEnemy>(Trace.Target.Get());
		const auto& Combat = *Enemy->GetCombat();
		if (!Combat.HasStatus(TDCombat::Knockdown))
		{
			return;
		}
		const double Height = ATDCubeEnemy::CenterHeight(Combat.GetRank());
		const FVector Point = Enemy->GetActorLocation();
		if (Combat.HasStatus(TDCombat::Airborne))
		{
			const FVector Foot(Point.X, Point.Y, GetOwner()->GetActorLocation().Z + 6.);
			Ink.Arc(Foot, Height + 11., 7., Teal);
			for (double Side : {-1., 1.})
			{
				const FVector Offset = Ink.Right * (Side * Height * .72);
				Ink.Beam(Point + Offset, Foot + Offset, 3.2, Teal * .8f);
			}
			return;
		}
		const FVector Halo = Point + Z * (Height + 35.);
		for (int32 I = 0; I < 3; ++I)
		{
			const double Angle = T * 13. + I * UE_TWO_PI / 3.;
			const FVector Axis(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
			Ink.Arc(Halo, Height + 5., 5., Gold * Fade, Angle - 1.2, 1.2);
			Ink.Glint(Halo + Axis * (Height + 5.), 17., Gold * (2.6f * Fade));
		}
		return;
	}
	if (Trace.Shape == EShape::Cable)
	{
		const FVector End = Trace.Target->GetActorLocation() + Z * 38.;
		const FVector Axis = (End - Hand).GetSafeNormal();
		const FVector Wing = FVector::CrossProduct(Axis, Ink.View).GetSafeNormal();
		Ink.Beam(Hand, End, 9., Teal * .6f);
		Ink.Beam(Hand, End, 3.8, Ice * 2.f);
		Ink.Beam(Trace.Center + Z * 38., End, 4., Teal * (.52f * Fade));
		for (double Side : {-1., 1.})
		{
			const FVector Elbow = End + Wing * (Side * 32.);
			Ink.Beam(End - Axis * 37., Elbow, 5., Teal * 2.f);
			Ink.Beam(Elbow, Elbow + Axis * 24. - Wing * (Side * 12.), 4., Ice);
		}
		Ink.Glint(FMath::Lerp(End, Hand, T), 30., Ice * 2.f);
		Ink.Arc(End, 53. - T * 14., 11., Teal * 2.f);
		return;
	}
	const FVector Center = Trace.Center + Z * 8.;
	if (Trace.Shape == EShape::Throw)
	{
		auto At = [&](float U) { return FMath::Lerp(Hand, Center, U) + Z * (640. * U * (1. - U)); };
		for (int32 I = 0; I < 10; ++I)
		{
			const float U = FMath::Max(0.f, T - .035f * I);
			Ink.Beam(At(U), At(FMath::Max(0.f, U - .035f)), 10. - I, Fire * (1.8f - .17f * I));
		}
		Ink.Glint(At(T), 49., Gold * 3.f);
		Ink.Arc(At(T), 23., 18., Fire * 3.f);
		Ink.Arc(Center, 86. - T * 52., 9., Gold);
		return;
	}
	const bool bBlast = Trace.Shape == EShape::Burst;
	const FLinearColor Color = bBlast ? Fire : Teal;
	const FLinearColor Core = bBlast ? Gold : Ice;
	const double Radius = Trace.Radius * (1. - FMath::Pow(1. - FMath::Min(T * 2.8, 1.), 3.));
	Ink.Arc(Center, Radius, Radius * .34, Color * (1.3f * Fade));
	Ink.Arc(Center, Radius, 7., Core * (2.f * Fade));
	if (bBlast)
	{
		Ink.Glint(Center + Z * 46., 128. * Fade, Gold * (1.9f * Fade));
	}
	const int32 Count = bBlast ? 12 : 8;
	for (int32 I = 0; I < Count; ++I)
	{
		const double A = I * UE_TWO_PI / Count + (bBlast ? T * 3.8 : .15);
		const FVector Out(FMath::Cos(A), FMath::Sin(A), 0.);
		const FVector Side(-Out.Y, Out.X, 0.);
		const FVector Tip = Center + Out * Radius + Z * (bBlast ? 18. + 148. * T * (1. - T) : 18.);
		if (bBlast)
		{
			// A swept cutting edge with a short ember trail. The outer ring is the actual damage radius.
			Ink.Quad(Tip - Out * 35. - Side * 25., Tip - Out * 11. - Side * 28.,
				Tip + Side * 20., Tip - Out * 7., Fire * Fade, Gold * (2.f * Fade));
			Ink.Arc(Center, Radius * .86, 18., Color * Fade, A - .34, .28, 24.);
		}
		else
		{
			Ink.Beam(Tip - Out * 57. + Side * 30., Tip, 7., Ice * Fade);
			Ink.Beam(Tip - Out * 57. - Side * 30., Tip, 7., Ice * Fade);
		}
	}
}
