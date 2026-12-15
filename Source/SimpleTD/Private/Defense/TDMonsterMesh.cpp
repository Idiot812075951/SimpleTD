#include "Defense/TDMonsterMesh.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Combat/TDCombatComponent.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDSinevaFX.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	template<class T>
	T* StarAsset(const FString& Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Monsters/StarDevourers/%s.%s"), *Name, *Name));
	}
}

void UTDMonsterMesh::Install(ATDCubeEnemy& Enemy)
{
	if (Enemy.GetNetMode() == NM_DedicatedServer || Enemy.FindComponentByClass<UTDMonsterMesh>())
	{
		return;
	}
	UTDMonsterMesh* Mesh = NewObject<UTDMonsterMesh>(&Enemy);
	Mesh->SetupAttachment(Enemy.GetRootComponent());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->SetBoundsScale(1.55f);
	Mesh->RegisterComponent();
	Mesh->AddTickPrerequisiteActor(&Enemy);
	UTDSinevaFX::Observe(Enemy);
}

bool UTDMonsterMesh::LoadFigure(const ATDCubeEnemy& Enemy)
{
	const ETDUnitRank Rank = Enemy.GetCombat()->GetRank();
	const bool bKing = Rank == ETDUnitRank::Boss;
	const bool bCrystal = Rank == ETDUnitRank::Elite;
	const bool bRunner = Enemy.IsRunner();
	const FString Model = bKing ? TEXT("King") : bCrystal ? TEXT("Crystal") : bRunner ? TEXT("Runner") : TEXT("Imp");
	const FString Family = bCrystal || bRunner ? TEXT("Quadruped") : TEXT("Biped");
	const FString Stride = bKing || bCrystal ? Model : Family;
	USkeletalMesh* Mesh = StarAsset<USkeletalMesh>(TEXT("SK_Star_") + Model);
	auto Clip = [](const FString& Group, const TCHAR* Action)
	{
		return StarAsset<UAnimSequence>(TEXT("A_Star_") + Group + TEXT("_") + Action);
	};
	Idle = Clip(Family, TEXT("Idle"));
	Move = Clip(Stride, TEXT("Move"));
	Attack = Clip(Stride, TEXT("Attack"));
	Hit = Clip(Family, TEXT("Hit"));
	Airborne = Clip(Family, TEXT("Airborne"));
	Land = Clip(Family, TEXT("Land"));
	Stun = Clip(Family, TEXT("Stun"));
	Death = Clip(Stride, TEXT("Death"));
	if (!Mesh || !Idle || !Move || !Attack || !Hit || !Airborne || !Stun || !Land || !Death)
	{
		UE_LOG(LogTemp, Error, TEXT("Incomplete Star Devourer assets for %s"), *Model);
		return false;
	}

	SetSkeletalMesh(Mesh);
	StandingOffset = FVector(0., 0., -ATDCubeEnemy::CenterHeight(Rank));
	// Local forward is the jaw direction. This also handles FBX axis conversion.
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const int32 Jaw = Ref.FindBoneIndex(TEXT("jaw"));
	if (!ensure(Jaw != INDEX_NONE))
	{
		return false;
	}
	StandingRotation = FRotator(0., -Ref.GetBoneAbsoluteTransform(Jaw).GetTranslation().Rotation().Yaw, 0.).Quaternion();
	SetFallPose(0.f);
	SetRelativeScale3D(FVector(bKing ? .78 : bCrystal ? .63 : bRunner ? .55 : .435));

	Enemy.GetCombat()->OnCue.AddWeakLambda(this, [this](const FGameplayCueParameters& Cue)
	{
		UAnimSingleNodeInstance* Anim = GetSingleNodeInstance();
		if (Cue.OriginalTag == TDCombat::ImpactCue && Anim && (Anim->GetAnimationAsset() == Move || Anim->GetAnimationAsset() == Idle))
		{
			Anim->SetAnimationAsset(Hit, false, 1.75f);
			Anim->SetPlaying(true);
		}
	});
	return true;
}

void UTDMonsterMesh::EndPlay(const EEndPlayReason::Type Reason)
{
	CastChecked<ATDCubeEnemy>(GetOwner())->GetCombat()->OnCue.RemoveAll(this);
	Super::EndPlay(Reason);
}

void UTDMonsterMesh::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	const ATDCubeEnemy& Enemy = *CastChecked<ATDCubeEnemy>(GetOwner());
	// A replicated actor can be discovered before its initial attribute bunch arrives.
	if (!GetSkeletalMeshAsset() && Enemy.GetCombat()->GetStat(ETDStat::MaxHealth) > 0.f && !LoadFigure(Enemy))
	{
		SetComponentTickEnabled(false);
		return;
	}
	if (GetSingleNodeInstance())
	{
		UpdateMotion(Enemy);
	}
	Super::TickComponent(DeltaTime, TickType, TickFunction);
}

void UTDMonsterMesh::SetFallPose(float Amount)
{
	// Rotate about the body center. The root, facing and gameplay hit location are untouched.
	bFallen = Amount > 0.f;
	const FQuat Tilt(FVector::ForwardVector, FMath::DegreesToRadians(86. * Amount));
	SetRelativeLocationAndRotation(Tilt.RotateVector(StandingOffset), Tilt * StandingRotation);
}

void UTDMonsterMesh::UpdateMotion(const ATDCubeEnemy& Enemy)
{
	UAnimSingleNodeInstance* Anim = GetSingleNodeInstance();
	const UAnimationAsset* Current = Anim->GetAnimationAsset();
	auto Play = [Anim, Current](UAnimSequence* Clip, bool bLoop = false, float Rate = 1.f)
	{
		if (Current != Clip)
		{
			Anim->SetAnimationAsset(Clip, bLoop, Rate);
			Anim->SetPlaying(true);
		}
	};
	const UTDCombatComponent& Unit = *Enemy.GetCombat();
	const bool bDown = Unit.IsAlive() && Unit.HasStatus(TDCombat::Knockdown);
	if (bFallen && !bDown)
	{
		SetFallPose(0.f);
	}
	if (!Unit.IsAlive())
	{
		Play(Death, false, Death->GetPlayLength() / ATDCubeEnemy::CorpseSeconds);
	}
	else if (bDown)
	{
		const auto [Remaining, Duration] = Unit.Clock(TDCombat::Knockdown);
		const float Flight = Unit.EffectStrength(TDCombat::Knockdown);
		if (Flight > 0.f && Duration - Remaining < Flight)
		{
			SetFallPose(FMath::SmoothStep(0.f, Flight * .8f, Duration - Remaining));
			Play(Airborne, true);
		}
		else
		{
			// Sample the landing from the replicated GE clock, including on a late join.
			const float Recovery = Duration - Flight;
			const float Progress = 1.f - FMath::Clamp(Remaining / FMath::Max(Recovery, UE_SMALL_NUMBER), 0.f, 1.f);
			SetFallPose(1.f - FMath::SmoothStep(.32f, 1.f, Progress));
			Play(Land);
			Anim->SetPlaying(false);
			Anim->SetPosition(Progress * Land->GetPlayLength(), false);
		}
	}
	else if (Unit.HasStatus(TDCombat::Airborne))
	{
		Play(Airborne, true);
	}
	else if (Unit.HasStatus(TDCombat::Stun))
	{
		Play(Stun, true);
	}
	else if (Enemy.IsWindingUp())
	{
		// The source actions have contact markers at 17/30 and 22/30 seconds.
		const float Contact = Unit.GetRank() == ETDUnitRank::Normal ? 17.f / 30.f : 22.f / 30.f;
		Play(Attack, false, Contact / ATDCubeEnemy::Windup);
	}
	else if (Current == Airborne)
	{
		Play(Land);
	}
	else if (!Anim->IsPlaying() || (Current != Hit && Current != Land && Current != Attack))
	{
		if (Enemy.IsApproaching())
		{
			Play(Move, true);
			Anim->SetPlayRate(FMath::Clamp(Unit.GetStat(ETDStat::MoveSpeed) / 100.f, .1f, 3.f));
		}
		else
		{
			Play(Idle, true);
		}
	}
}
