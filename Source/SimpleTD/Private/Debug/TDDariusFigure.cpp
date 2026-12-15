#include "TDDariusFigure.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Hero/TDGA_Sweep.h"
#include "Combat/TDAnimNotify_AbilityEvent.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Hero/TDHeroSkills.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDCombatInk.h"
#include "Defense/TDDefenseTower.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"

namespace TDDariusFX
{
	const FName Attack(TEXT("Attack")), Q(TEXT("Q")), W(TEXT("W")), E(TEXT("E")), R(TEXT("R"));
	const FName Edge(TEXT("fx_edge")), Hook(TEXT("fx_hook"));
	const FLinearColor Crimson(1.f,.019f,.026f);
	const FLinearColor Ember(1.f,.29f,.045f);
	const FLinearColor Gold(1.f,.86f,.43f);
	const FLinearColor Jade(.05f,1.f,.48f);
}

namespace
{
	// Cosmetic curves use -1 at start, 0 at impact, 1 at the end of recovery.
	// Moving a notify or changing attack speed also retimes the trail and telegraph.
	float SwingPhase(const UAnimMontage& Montage, float Position)
	{
		float Impact = 0.f;
		float Recovery = Montage.GetPlayLength();
		for (const FAnimNotifyEvent& Event : Montage.Notifies)
		{
			const auto* Notify = Cast<UTDAnimNotify_AbilityEvent>(Event.Notify);
			if (!Notify)
			{
				continue;
			}
			if (Notify->EventTag == TDAbilityEvent::Impact)
			{
				Impact = Event.GetTime();
			}
			else if (Notify->EventTag == TDAbilityEvent::RecoveryEnd)
			{
				Recovery = Event.GetTime();
			}
		}
		if (Impact <= 0.f || Recovery <= Impact)
		{
			return -1.f;
		}
		return Position < Impact ? Position / Impact - 1.f : (Position - Impact) / (Recovery - Impact);
	}

	template<class T>
	T* Art(const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Darius/%s.%s"), Name, Name));
	}
}

ATDDariusFigure::ATDDariusFigure()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plinth"));
	SetRootComponent(Base);
	FX = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SpellFX"));
	FX->SetupAttachment(Base);
	FX->SetAbsolute(true, true, true);
	FX->SetCastShadow(false);
	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BleedDrops"));
	Crests = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FiveStackCrests"));
	for (UInstancedStaticMeshComponent* Marks : {Drops.Get(), Crests.Get()})
	{
		Marks->SetupAttachment(Base);
		Marks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Marks->SetGenerateOverlapEvents(false);
		Marks->SetCastShadow(false);
		Marks->SetCanEverAffectNavigation(false);
	}
	for (UPrimitiveComponent* Component : TArray<UPrimitiveComponent*>{Base.Get(), FX.Get()})
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
	}
}

void ATDDariusFigure::Install(UTDCombatComponent& Tower)
{
	USkeletalMeshComponent* Mesh = Tower.GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	if (!Mesh || !Mesh->GetAnimInstance())
	{
		return;
	}
	ATDDariusFigure* V = Tower.GetWorld()->SpawnActor<ATDDariusFigure>();
	V->Hero = Mesh;
	V->SetActorLocation(Mesh->GetComponentLocation());
	V->SetActorScale3D(Mesh->GetComponentScale());
	V->FX->SetWorldTransform(FTransform::Identity);
	V->Base->SetStaticMesh(Art<UStaticMesh>(TEXT("SM_SharedPlinth")));
	V->Vinyl = V->Hero->CreateDynamicMaterialInstance(0);
	V->Drops->SetStaticMesh(Art<UStaticMesh>(TEXT("SM_DariusBleed")));
	V->Crests->SetStaticMesh(Art<UStaticMesh>(TEXT("SM_DariusCrest")));
	V->FX->SetMaterial(0, Art<UMaterialInterface>(TEXT("M_DariusArc")));
	V->Burst = Art<UNiagaraSystem>(TEXT("NS_DariusSparks"));
	V->Source = &Tower;
	const auto& Actor = *CastChecked<ATDDefenseTower>(Tower.GetOwner());
	V->Radius = Actor.SkillRange(TEXT("Q"));
	V->ApprehendRadius = Actor.SkillRange(TEXT("E"));
	for (const auto& Unit : Tower.GetTargets())
	{
		if (Unit.IsValid())
		{
			V->TrackUnit(Unit.Get());
		}
	}
	Tower.OnTargetAdded.AddUObject(V, &ATDDariusFigure::TrackUnit);
	if (Tower.GetNetMode() == NM_Client)
	{
		for (TActorIterator<ATDCubeEnemy> It(Tower.GetWorld()); It; ++It)
		{
			V->TrackReplica(*It);
		}
		V->ReplicaSpawned = Tower.GetWorld()->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(V, &ATDDariusFigure::TrackReplica));
	}
	Tower.OnCue.AddUObject(V, &ATDDariusFigure::PlayCue);
	Tower.OnReset.AddUObject(V, &ATDDariusFigure::Reset);
	Tower.OnEffectsChanged.AddUObject(V, &ATDDariusFigure::UpdateStatus);
	V->Reset();
}

void ATDDariusFigure::TrackReplica(AActor* Actor)
{
	if (ATDCubeEnemy* Enemy = Cast<ATDCubeEnemy>(Actor))
	{
		TrackUnit(Enemy->GetCombat());
	}
}

void ATDDariusFigure::TrackUnit(UTDCombatComponent* Unit)
{
	Enemies.RemoveAll([](const FMarkTarget& Enemy) { return !Enemy.Unit.IsValid(); });
	if (Enemies.ContainsByPredicate([Unit](const FMarkTarget& Enemy) { return Enemy.Unit == Unit; }))
	{
		return;
	}
	Enemies.Add({Unit});
	Unit->OnCue.AddWeakLambda(this, [this](const FGameplayCueParameters& Cue)
	{
		if (Source.IsValid() && Cue.Instigator.Get() == Source->GetOwner())
		{
			PlayCue(Cue);
		}
	});
	Unit->OnDamaged.AddWeakLambda(this, [this, Unit](const FTDHit& Hit, const FTDDamageResult& Result)
	{
		if (Hit.Source == Source && Hit.Kind == ETDHitKind::Periodic && Result.Landed())
		{
			for (FMarkTarget& Enemy : Enemies)
			{
				if (Enemy.Unit.Get() == Unit)
				{
					Enemy.LastPulse = GetWorld()->GetTimeSeconds();
					break;
				}
			}
		}
	});
}

void ATDDariusFigure::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ReplicaSpawned.IsValid())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(ReplicaSpawned);
	}
	if (Source.IsValid())
	{
		Source->OnTargetAdded.RemoveAll(this);
		Source->OnCue.RemoveAll(this);
		Source->OnReset.RemoveAll(this);
		Source->OnEffectsChanged.RemoveAll(this);
	}
	for (const FMarkTarget& Enemy : Enemies)
	{
		if (Enemy.Unit.IsValid())
		{
			Enemy.Unit->OnDamaged.RemoveAll(this);
			Enemy.Unit->OnCue.RemoveAll(this);
		}
	}
	Super::EndPlay(Reason);
}

void ATDDariusFigure::Reset()
{
	Hits.Reset();
	Links.Reset();
	Trail.Reset();
	Active = NAME_None;
	Drops->ClearInstances();
	Crests->ClearInstances();
	for (FMarkTarget& Enemy : Enemies)
	{
		Enemy.LastPulse = -1.;
	}
	Forward = Source->GetOwner()->GetActorForwardVector();
	FX->ClearAllMeshSections();
	UpdateStatus();
}

void ATDDariusFigure::UpdateStatus()
{
	bRage = Source->HasStatus(TDStatus::BloodRage);
	bArmed = Source->HasStatus(TDKit::Charge);
}

void ATDDariusFigure::StartMotion(FName Motion, FVector Aim)
{
	Active = Motion;
	bSweepHealed = false;
	++Played;
	Trail.Reset();
	Forward = (Aim - GetActorLocation()).GetSafeNormal2D();
	StartTime = GetWorld()->GetTimeSeconds();
}

void ATDDariusFigure::OnKnockup(AActor* Target, FVector End)
{
	Links.Add({Target, Target->GetActorLocation(), End, GetWorld()->GetTimeSeconds()});
}

void ATDDariusFigure::PlayCue(const FGameplayCueParameters& Cue)
{
	const FGameplayTag Tag = Cue.OriginalTag;
	if (Tag == TDCombat::ImpactCue)
	{
		const bool bExecute = Cue.RawMagnitude > 0.f &&
			Cue.AggregatedSourceTags.HasTagExact(TDKit::Finish);
		OnHit(Cue.Location, bExecute);
	}
	else if (Tag == TDKit::CueLink)
	{
		if (AActor* Body = Cue.EffectCauser.Get())
		{
			OnKnockup(Body, Cue.Location);
		}
	}
	else if (Tag == TDKit::CueHeal)
	{
		OnSweepHealed();
	}
	else
	{
		static const TMap<FGameplayTag, FName> Motions = {
			{TDKit::CueAttack, TDDariusFX::Attack}, {TDKit::CueQ, TDDariusFX::Q}, {TDKit::CueW, TDDariusFX::W}, {TDKit::CueE, TDDariusFX::E}, {TDKit::CueR, TDDariusFX::R}
		};
		const FName Motion = Motions.FindRef(Tag);
		if (!Motion.IsNone())
		{
			StartMotion(Motion, Cue.Location);
		}
	}
}

void ATDDariusFigure::OnHit(FVector Point, bool bExecute)
{
	Hits.Add({Point, GetWorld()->GetTimeSeconds(), bExecute, Active == TDDariusFX::R, Active == TDDariusFX::Q && bSweepHealed});
	if (Burst)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Burst, Point, FRotator::ZeroRotator,
			FVector(bExecute ? .67f : .27f), true, true, ENCPoolMethod::AutoRelease);
	}
}

void ATDDariusFigure::OnSweepHealed()
{
	// Target and caster cues travel on different actor channels and may arrive in either order.
	bSweepHealed = true;
	for (FStrike& Hit : Hits)
	{
		if (Hit.Time >= StartTime)
		{
			Hit.bSiphon = true;
		}
	}
}

void ATDDariusFigure::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Source.IsValid() || !IsValid(Hero))
	{
		Destroy();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const UAnimInstance* Instance = Hero->GetAnimInstance();
	const UAnimMontage* Clip = Instance ? Instance->GetCurrentActiveMontage() : nullptr;
	const float Swing = Clip ? SwingPhase(*Clip, Instance->Montage_GetPosition(Clip)) : -1.f;
	if (!Clip && Now > StartTime + .3)
	{
		Active = NAME_None;
	}
	Hits.RemoveAll([Now](const FStrike& H) { return Now - H.Time > .58; });
	Links.RemoveAll([Now](const FLink& L) { return !L.Target.IsValid() || Now - L.Time > .34; });
	Trail.RemoveAll([Now](const FSample& S) { return Now - S.Time > .155; });
	const bool bTrail = (Active == TDDariusFX::Q && Swing >= -.2f && Swing <= .55f) ||
		((Active == TDDariusFX::W || Active == TDDariusFX::Attack) && Swing >= -.25f && Swing <= .4f) ||
		(Active == TDDariusFX::R && Swing >= -.25f && Swing <= .15f);
	if (bTrail)
	{
		Trail.Add({Hero->GetSocketLocation(TDDariusFX::Edge), Hero->GetSocketLocation(TDDariusFX::Hook), Now});
	}
	if (Vinyl)
	{
		const float Pulse = bRage ? 1.8f + .57f * FMath::Sin(Now * 10.) : 0.f;
		Vinyl->SetVectorParameterValue(TEXT("Rage"), TDDariusFX::Crimson * Pulse);
	}
	DrawEffects(Swing);
}

FString ATDDariusFigure::Describe() const
{
	const UAnimInstance* Anim = Hero->GetAnimInstance();
	const UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	return FString::Printf(TEXT("Motion=%s Played=%d ABP=%s Montage=%.3f Edge=%s Rage=%d Armed=%d Marks=%d Drops=%d Trail=%d Links=%d Hits=%d"),
		*Active.ToString(), Played, *GetNameSafe(Anim ? Anim->GetClass() : nullptr),
		Montage ? Anim->Montage_GetPosition(Montage) : -1.f, *Hero->GetSocketLocation(TDDariusFX::Edge).ToCompactString(),
		bRage, bArmed, Crests->GetInstanceCount(), Drops->GetInstanceCount(), Trail.Num(), Links.Num(), Hits.Num());
}

namespace
{
	// Instance changes are rare. Reuse buffers while the orbit alone moves.
	void PlaceMarks(UInstancedStaticMeshComponent* Mesh, const TArray<FTransform>& Poses)
	{
		if (Mesh->GetInstanceCount() != Poses.Num())
		{
			Mesh->ClearInstances();
			if (!Poses.IsEmpty())
			{
				Mesh->AddInstances(Poses, false, true, false);
			}
		}
		else if (!Poses.IsEmpty())
		{
			Mesh->BatchUpdateInstancesTransforms(0, Poses, true, true, true);
		}
	}

	using TDVisual::FInk;
}

void ATDDariusFigure::DrawEffects(float Swing)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Eye;
	FRotator Camera;
	PC->GetPlayerViewPoint(Eye,Camera);
	FInk Ink;
	Ink.Right=Camera.RotateVector(FVector::RightVector);
	Ink.Up=Camera.RotateVector(FVector::UpVector);
	Ink.View=Camera.Vector();
	const FVector Z=FVector::UpVector;
	const FVector Center=GetActorLocation();
	const FVector Ground(Center.X,Center.Y,5.);
	const double Now=GetWorld()->GetTimeSeconds();
	const FVector Blade=Hero->GetSocketLocation(TDDariusFX::Edge);
	const FVector Tip=Hero->GetSocketLocation(TDDariusFX::Hook);
	const double Facing=FMath::Atan2(Forward.Y,Forward.X);
	// Place the test range lines in the world so the figure occludes them.
	if (Active != TDDariusFX::Q)
	{
		const float Reach = Source->GetStat(ETDStat::AttackRange);
		Ink.Arc(Ground, Reach > 0.f ? Reach : Radius, 2.,FLinearColor(.026f,.146f,.185f));
	}
	for (int32 K=0; K<36; ++K)
	{
		Ink.Arc(Ground,ApprehendRadius,2.5,FLinearColor(.218f,.121f,.035f),K*UE_TWO_PI/36.,.12);
	}
	if (bRage)
	{
		for (int32 K=0; K<3; ++K)
		{
			Ink.Arc(Center+Z*5.,98.,21.,TDDariusFX::Crimson*2.5f,Now*4.+K*2.094,1.7,31.);
		}
		for (int32 K=0; K<13; ++K)
		{
			const double T=FMath::Frac(Now*1.36+K*.618);
			const double A=K*2.4+T*2.;
			const FVector P=Center+FVector(FMath::Cos(A)*80.,FMath::Sin(A)*80.,T*172.);
			Ink.Beam(P,P+Z*(24.*(1.-T)),2.4,TDDariusFX::Crimson*(3.f*(1.-T)));
		}
	}
	if (bArmed || (Active == TDDariusFX::W && Swing < .4f))
	{
		Ink.Beam(Blade,Tip,7,TDDariusFX::Crimson*1.9f);
		Ink.Glint(Blade,21.+6.*FMath::Sin(Now*14.),TDDariusFX::Ember*3.f);
	}
	for (int32 I=1; I<Trail.Num(); ++I)
	{
		const FSample& A=Trail[I-1];
		const FSample& B=Trail[I];
		const float Strength=FMath::Clamp(1.-(Now-A.Time)/.16,0.,1.);
		const FVector H0=FMath::Lerp(A.Edge,A.Hook,.67), H1=FMath::Lerp(B.Edge,B.Hook,.67);
		Ink.Quad(H0,H1,B.Edge,A.Edge,TDDariusFX::Crimson*(.06f*Strength),TDDariusFX::Crimson*(3.f*Strength));
		Ink.Beam(A.Edge,B.Edge,2.7,TDDariusFX::Gold*(2.8f*Strength));
	}
	if (Active == TDDariusFX::Q && Swing >= -.8f && Swing <= .6f)
	{
		const float T = FMath::Clamp((Swing + .8f) / .6f, 0.f, 1.f);
		Ink.Arc(Ground,Radius,42.,TDDariusFX::Crimson*(.28f+T*.82f));
		Ink.Arc(Ground,Radius,4.,TDDariusFX::Ember*1.8f);
		for (int32 K=0; K<8; ++K)
		{
			Ink.Arc(Ground,Radius-48.,5.,TDDariusFX::Ember*.9f,Now+K*.7854,.64);
		}
		if (Swing >= -.2f)
		{
			const double Angle = Facing + UE_TWO_PI * (Swing < 0.f ? Swing * 2.15 : Swing * .95);
			for (int32 I=0; I<7; ++I)
			{
				const float Fade = (1.f - I / 7.f) * FMath::Clamp((.6f - Swing) * 4.f, 0.f, 1.f);
				const double A=Angle+.43*I;
				const FVector P=Ground+Z*(62.-I*3.);
				Ink.Arc(P,Radius-3.,78.-I*7.,TDDariusFX::Crimson*(2.75f*Fade),A,.44);
				Ink.Arc(P,Radius,6.,TDDariusFX::Gold*(3.f*Fade),A,.44);
			}
		}
	}
	if (Active == TDDariusFX::E && Swing > -.6f && Swing < .2f)
	{
		Ink.Beam(Blade,Tip,3.,TDDariusFX::Gold*2.f);
		Ink.Glint(Tip,22.,TDDariusFX::Ember*3.f);
	}
	for (const FLink& L : Links)
	{
		const double T=(Now-L.Time)/.34;
		const FVector P=L.Target->GetActorLocation();
		Ink.Beam(P,Tip,3.,TDDariusFX::Ember*(2.*(1.-T)));
		Ink.Beam(L.Start,L.End,8.,TDDariusFX::Crimson*(1.-T));
		Ink.Arc(P,49.,12.,TDDariusFX::Gold*(1.-T),Now*8.,5.,20.);
	}
	if (Active == TDDariusFX::R && Swing >= -.25f && Swing < .25f)
	{
		const float Fade = FMath::Clamp((.25f - Swing) * 4.f, 0.f, 1.f);
		for (int32 I=1; I<4; ++I)
		{
			const FVector P=Blade-Forward*(I*11.);
			Ink.Beam(P,P+Z*(155.-I*21.)-Forward*44.,8.-I,TDDariusFX::Crimson*(Fade*1.6f));
		}
	}
	if (Active == TDDariusFX::R && Swing >= 0.f && Swing < .8f)
	{
		const double U = Swing / .8;
		Ink.Arc(Center+Z*4.,60.+U*119.,19.,TDDariusFX::Ember*(2.*(1.-U)));
	}
	TArray<FTransform> DropPoses;
	TArray<FTransform> CrestPoses;
	const FQuat FacingCamera = FRotationMatrix::MakeFromXZ(Ink.Right, -Ink.View).ToQuat();
	// Move towards the camera along the same projection ray. Scale identically to keep the
	// original on-screen size even when the target is pulled behind the figurine's head.
	auto MarkPose = [&](FVector Position, double Size)
	{
		constexpr double DepthRatio = .62;
		return FTransform(FacingCamera, FMath::Lerp(Eye, Position, DepthRatio), FVector(Size * DepthRatio));
	};
	static const FGameplayTag Wound = TDStatus::Bleed;
	for (const FMarkTarget& Target : Enemies)
	{
		UTDCombatComponent* Enemy = Target.Unit.Get();
		if (!Enemy || !Enemy->IsAlive())
		{
			continue;
		}
		const FVector P=Enemy->GetOwner()->GetActorLocation();
		constexpr int32 MaxDrops = 5;
		const int32 Count = FMath::Clamp(Enemy->GetStacks(Wound, Source.Get()), 0, MaxDrops);
		if (Count > 0)
		{
			// Project the orbit in front of the target so all five droplets stay readable.
			const FVector Anchor = P + (Eye-P).GetSafeNormal() * 101.;
			const double Pulse = FMath::Max(0., 1. - (Now - Target.LastPulse) / .28);
			const double Phase = Now * .92;
			for (int32 I = 0; I < Count; ++I)
			{
				const double Angle = Phase + UE_TWO_PI * I / Count;
				const double Depth = FMath::Sin(Angle);
				const FVector Offset = Ink.Right * (FMath::Cos(Angle) * (57. + 5. * Pulse))
					+ Ink.Up * (9. + Depth * 43. + 2. * FMath::Sin(2. * Angle + Now * 3.));
				const double Size = 1.18 - .08 * Depth + .24 * Pulse;
				DropPoses.Add(MarkPose(Anchor + Offset, Size));
			}
			if (Count == MaxDrops)
			{
				double Height = 125. + 3. * FMath::Sin(Now * 3.6);
				double Size = .92 + .09 * Pulse;
				FVector2D Origin, Above;
				if (PC->ProjectWorldLocationToScreen(Anchor, Origin) &&
					PC->ProjectWorldLocationToScreen(Anchor + Ink.Up * 100., Above) && Origin.Y > Above.Y)
				{
					int32 Width, ViewHeight;
					PC->GetViewportSize(Width, ViewHeight);
					const double Top = 69. * FMath::Clamp(Width / 1320., .74, 1.6);
					const double Space = (Origin.Y - Top) * 100. / (Origin.Y - Above.Y);
					Size = FMath::Min(Size, FMath::Clamp((Space - 68.) / 90., .58, 1.));
					Height = FMath::Min(Height, Space - Size * 45.);
				}
				// Compact embedded viewports can have less than a crest's height above the target.
				const double Side = Height < 82. ? (FVector::DotProduct(Anchor-Eye, Ink.Right) < 0. ? -95. : 95.) : 0.;
				const FVector Emblem = Anchor + Ink.Up * FMath::Max(Height, 20.) + Ink.Right * Side;
				CrestPoses.Add(MarkPose(Emblem, Size));
				const FVector Foot = Anchor + Ink.Up * 44. - Ink.Right * 11. + Ink.View * 8.;
				const FVector Peak = Emblem + Ink.Right * 12. + Ink.Up * 51. + Ink.View * 8.;
				const FVector Core = Emblem + Ink.View * 8.;
				Ink.Quad(Core-Ink.Right*11., Core+Ink.Right*11., Foot, Foot, TDDariusFX::Crimson*.84f, FLinearColor::Black);
				Ink.Quad(Core-Ink.Right*9., Core+Ink.Right*9., Peak, Peak, TDDariusFX::Crimson*.68f, FLinearColor::Black);
			}
		}
		if (Enemy->HasStatus(TDCombat::Slow))
		{
			Ink.Arc(P-Z*37.,58.,9.,FLinearColor(.24f,.64f,1.8f),Now*5.,5.5,16.);
			Ink.Arc(P-Z*32.,58.,7.,FLinearColor(.22f,.59f,1.6f),-Now*5.,4.,9.);
		}
	}
	for (const FStrike& H : Hits)
	{
		const double Age=Now-H.Time;
		const float Fade=FMath::Max(0.,1.-Age/.34);
		const FVector P=H.Point;
		if (Fade>0.)
		{
			Ink.Glint(P-Ink.View*70.,56.*Fade,TDDariusFX::Gold*(3.f*Fade));
			Ink.Arc(FVector(P.X,P.Y,7.),55.+Age*200.,16.,TDDariusFX::Ember*(2.f*Fade));
			for (int32 K=0; K<8; ++K)
			{
				const FVector D=Ink.Right*FMath::Cos(K*.7854)+Ink.Up*FMath::Sin(K*.7854);
				const FVector Start=P-Ink.View*68.+D*(26.+Age*134.);
				Ink.Beam(Start,Start+D*(32.f*Fade),2.*Fade,TDDariusFX::Ember*(3.f*Fade));
			}
			if (H.bFinish)
			{
				const double Width=H.bExecute ? 32. : 10.;
				const FVector BasePoint = P-Ink.View*54.-Z*38.;
				const FVector Peak = BasePoint+Z*332.;
				const FVector Side = Ink.Right*Width*Fade;
				Ink.Quad(BasePoint-Side,BasePoint+Side,Peak+Side*.12,Peak-Side*.12,TDDariusFX::Crimson*2.f,TDDariusFX::Crimson*.03f);
				Ink.Quad(BasePoint-Side*.19,BasePoint+Side*.19,Peak,Peak,TDDariusFX::Gold*2.f,TDDariusFX::Ember*.18f);
			}
		}
		if (H.bExecute)
		{
			const double Size = FMath::Max(0., 1.-Age/.58);
			const FVector Point = P + Ink.Up * (117.+Age*82.) - Ink.View * 98.;
			CrestPoses.Add(MarkPose(Point, Size));
		}
		if (H.bSiphon)
		{
			for (int32 K=0; K<5; ++K)
			{
				const double U=FMath::Clamp(Age*2.38-K*.063,0.,1.);
				const FVector A=FMath::Lerp(P,Center+Z*84.,U)+Z*(97.*FMath::Sin(U*UE_PI));
				Ink.Glint(A,16.-K*2.,TDDariusFX::Jade*(2.7f-K*.35f));
			}
			if (Age>.27)
			{
				Ink.Arc(Center+Z*((Age-.27)*280.),68.,17.,TDDariusFX::Jade*1.3f,Now*9.,5.,26.);
			}
		}
	}
	PlaceMarks(Drops, DropPoses);
	PlaceMarks(Crests, CrestPoses);
	if (Ink.Points.IsEmpty())
	{
		if (FX->GetNumSections()>0)
		{
			FX->ClearAllMeshSections();
		}
		return;
	}
	FX->CreateMeshSection_LinearColor(0,Ink.Points,Ink.Triangles,{},{},Ink.Colors,{},false,false);
}
