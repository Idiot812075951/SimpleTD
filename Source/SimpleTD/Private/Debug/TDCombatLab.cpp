#include "Debug/TDCombatLab.h"
#include "TDDariusFigure.h"
#include "EngineUtils.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Defense/TDDefenseTower.h"
#include "Defense/TDDefenseMode.h"
#include "Hero/TDHeroSkills.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace TDTraining
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Poke, "Ability.Lab.Poke");
	const FVector Homes[] = { {0, 190, 50}, {210, -125, 50}, {-110, -435, 50} };

	AStaticMeshActor* Shape(UWorld* World, const TCHAR* MeshPath, const FVector& Location,
		const FVector& Scale, const FLinearColor& Color)
	{
		AStaticMeshActor* Body = World->SpawnActor<ATDLabUnit>();
		UStaticMeshComponent* Mesh = Body->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
		Body->SetActorLocation(Location);
		Body->SetActorScale3D(Scale);
		UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Darius/M_LabVinyl.M_LabVinyl"), nullptr, LOAD_NoWarn);
		if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, Paint))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
		return Body;
	}
}

UAbilitySystemComponent* ATDLabUnit::GetAbilitySystemComponent() const
{
	return FindComponentByClass<UTDCombatComponent>();
}

void ATDLabUnit::GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (auto* Unit = FindComponentByClass<UTDCombatComponent>(); Unit && EventType == EGameplayCueEvent::Executed)
	{
		Unit->OnCue.Broadcast(Parameters);
	}
}

ATDCombatLab::ATDCombatLab()
{
	DefaultPawnClass = nullptr;
	HUDClass = ATDCombatLabHUD::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

UTDCombatComponent* ATDCombatLab::SpawnTarget(const FVector& Position)
{
	AStaticMeshActor* Body = TDTraining::Shape(GetWorld(), TEXT("/Engine/BasicShapes/Cube.Cube"),
		Position, FVector(.8, .8, 1.), FLinearColor(.46f, .112f, .058f));
	UTDCombatComponent* Combat = NewObject<UTDCombatComponent>(Body);
	Combat->RegisterComponent();
	return Combat;
}

void ATDCombatLab::StartPlay()
{
	Super::StartPlay();
	UWorld* World = GetWorld();
	TDTraining::Shape(World, TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0, 0, -10),
		FVector(65, 65, .2), FLinearColor(.10f, .14f, .195f));
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-58, 40, 0));
	Sun->GetLightComponent()->SetIntensity(3.6f);

	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		const FVector Eye(-976, 0, 1020);
		ACameraActor* Camera = World->SpawnActor<ACameraActor>(Eye, (FVector(0,0,54) - Eye).Rotation());
		UCameraComponent* View = Camera->GetCameraComponent();
		View->SetFieldOfView(46.5f);
		View->PostProcessSettings.bOverride_AutoExposureBias = true;
		View->PostProcessSettings.AutoExposureBias = -.68f;
		View->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
		View->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
		View->PostProcessSettings.bOverride_ReflectionMethod = true;
		View->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
		View->PostProcessSettings.bOverride_MotionBlurAmount = true;
		View->PostProcessSettings.MotionBlurAmount = 0.f;
		View->PostProcessSettings.bOverride_BloomIntensity = true;
		View->PostProcessSettings.BloomIntensity = .28f;
		View->bConstrainAspectRatio = false;
		View->PostProcessSettings.bOverride_AutoExposureMethod = true;
		View->PostProcessSettings.AutoExposureMethod = AEM_Manual;
		View->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		View->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
		PC->bAutoManageActiveCameraTarget = false;
		PC->SetViewTarget(Camera);
	}

	Tower = World->SpawnActor<ATDDefenseTower>(ATDDefenseMode::ResolveHero(TEXT("Darius")))->GetCombat();
	for (const FVector& Home : TDTraining::Homes)
	{
		UTDCombatComponent* Target = SpawnTarget(Home);
		Tower->Track(Target);
		const int32 Index = Targets.Add(Target);
		Windups.Add(0.f);
		Target->OnInterrupted.AddWeakLambda(this, [this, Index]()
		{
			if (Windups[Index] < .8f)
			{
				++Interrupts;
			}
			Windups[Index] = 4.f;
		});
	}
	ResetLab();
	ATDDariusFigure::Install(*Tower);
}

void ATDCombatLab::ResetLab()
{
	Selected = 0;
	Interrupts = 0;
	bAutoAttack = false;
	Tower->InitializeCombat({{ETDStat::MaxHealth, 1000.f}, {ETDStat::MaxMana, 250.f}, {ETDStat::ManaRegen, 10.f}, {ETDStat::AttackDamage, 80.f}});
	Tower->ApplyHit(Tower->MakeHit(400.f, ETDDamageType::True, TDTraining::Poke));
	for (int32 Index = 0; Index < Targets.Num(); ++Index)
	{
		Targets[Index]->InitializeCombat({{ETDStat::MaxHealth, 1400.f}, {ETDStat::Armor, 60.f},
			{ETDStat::MoveSpeed, 75.f}, {ETDStat::Tenacity, .25f}}, Index == 0 ? ETDUnitRank::Elite : ETDUnitRank::Normal);
		Targets[Index]->GetOwner()->SetActorLocation(TDTraining::Homes[Index]);
		Windups[Index] = 3.f + Index;
	}
	CastChecked<ATDDefenseTower>(Tower->GetOwner())->GrantLoadout(*Tower, false);
	LastAction = TEXT("Ready");
}

bool ATDCombatLab::RunCommand(FName Command)
{
	if (!Tower)
	{
		return false;
	}
	if (Command == TEXT("Reset"))
	{
		ResetLab();
		return true;
	}
	if (Command == TEXT("Auto"))
	{
		bAutoAttack = !bAutoAttack;
		return true;
	}
	if (Command == TEXT("Next"))
	{
		Selected = (Selected + 1) % Targets.Num();
		return true;
	}

	const bool bStarted = Tower->TryStart(Command, Targets[Selected]);
	LastAction = Command.ToString() + (bStarted ? TEXT(" OK") : TEXT(" blocked / range"));
	return bStarted;
}

void ATDCombatLab::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Tower)
	{
		return;
	}
	static const TPair<FKey, FName> Keys[] = {
		{EKeys::Q, TEXT("Q")}, {EKeys::W, TEXT("W")}, {EKeys::E, TEXT("E")}, {EKeys::R, TEXT("R")},
		{EKeys::SpaceBar, TEXT("Attack")}, {EKeys::T, TEXT("Auto")}, {EKeys::Tab, TEXT("Next")},
		{EKeys::BackSpace, TEXT("Reset")}
	};
	for (const auto& Pair : Keys)
	{
		if (PC->WasInputKeyJustPressed(Pair.Key))
		{
			RunCommand(Pair.Value);
		}
	}
	if (bAutoAttack && !Tower->IsBusy() && Tower->Cooldown(TEXT("Attack")) <= 0.f)
	{
		Tower->TryStart(TEXT("Attack"), Targets[Selected]);
	}
	for (int32 Index = 0; Index < Targets.Num(); ++Index)
	{
		UTDCombatComponent* Target = Targets[Index];
		if (!Target->IsAlive() || Target->HasStatus(TDCombat::BlockMovement))
		{
			continue;
		}
		AActor* Body = Target->GetOwner();
		Body->SetActorLocation(FMath::VInterpConstantTo(Body->GetActorLocation(), TDTraining::Homes[Index],
			DeltaSeconds, Target->GetStat(ETDStat::MoveSpeed)));
		Windups[Index] -= DeltaSeconds;
		if (Windups[Index] <= 0.f && !Target->HasStatus(TDCombat::BlockAttacks))
		{
			// Keep the range alive for manual debugging even when the editor is unattended.
			const float Damage = FMath::Min(10.f, Tower->GetVitals().Health - 1.f);
			Tower->ApplyHit(Target->MakeHit(Damage, ETDDamageType::Physical, TDTraining::Poke));
			Windups[Index] = 4.f;
		}
	}
}

FString ATDCombatLab::Describe() const
{
	if (!Tower)
	{
		return TEXT("Not started");
	}
	FString Report = FString::Printf(TEXT("%s HP=%.0f Auto=%d Selected=%d Interrupts=%d"),
		*LastAction, Tower->GetVitals().Health, bAutoAttack, Selected + 1, Interrupts);
	for (const auto& Unit : Targets)
	{
		Report += FString::Printf(TEXT(" [HP=%.1f stacks=%d speed=%.0f range=%.0f]"), Unit->GetVitals().Health,
			Unit->GetStacks(TDStatus::Bleed, Tower), Unit->GetStat(ETDStat::MoveSpeed),
			Unit->GetOwner()->GetActorLocation().Size2D());
	}
	for (TActorIterator<ATDDariusFigure> It(GetWorld()); It; ++It)
	{
		Report += TEXT(" | ");
		Report += It->Describe();
	}
	return Report;
}

void ATDCombatLabHUD::DrawHUD()
{
	Super::DrawHUD();
	const ATDCombatLab* Lab = GetWorld()->GetAuthGameMode<ATDCombatLab>();
	if (!Canvas || !Lab || !Lab->Tower)
	{
		return;
	}
	const FLinearColor Ink(.025f, .035f, .05f, .92f);
	const FLinearColor Cyan(.2f, .85f, 1.f);
	const FLinearColor Amber(1.f, .55f, .12f);
	const float Scale = FMath::Clamp(Canvas->SizeX / 1320.f, .74f, 1.6f);
	const float FontScale = Scale * 1.18f;
	for (int32 Index = 0; Index < Lab->Targets.Num(); ++Index)
	{
		const UTDCombatComponent* Target = Lab->Targets[Index];
		const FVector P = Project(Target->GetOwner()->GetActorLocation() + FVector(0, 0, 84));
		const FTDVitals& HP = Target->GetVitals();
		const bool bSelected = Lab->Selected == Index;
		const bool bRight = P.X > Canvas->SizeX * .5;
		const float X = FMath::Clamp(float(P.X) + (bRight ? 90.f : -230.f) * Scale, 6.f, Canvas->SizeX - 146.f * Scale);
		const float NearEdge = X + (bRight ? 0.f : 140.f) * Scale;
		const bool bAtBorder = FMath::Abs(P.X - NearEdge) < 77.f * Scale;
		const float Y = FMath::Clamp(float(P.Y) - (bAtBorder ? 108.f : 17.f) * Scale, 67.f * Scale, Canvas->SizeY - 120.f * Scale);
		DrawLine(P.X, P.Y, NearEdge, Y + 20 * Scale, Ink, 1.f);
		DrawRect(Ink, X, Y, 140 * Scale, 44 * Scale);
		DrawRect(Amber, X, Y + 40 * Scale, 140 * Scale * HP.Health / HP.MaxHealth, 4 * Scale);
		DrawText(FString::Printf(TEXT("%s%d    HP %.0f    x%d"), bSelected ? TEXT("> ") : TEXT("  "), Index + 1,
			HP.Health, Target->GetStacks(TDStatus::Bleed, Lab->Tower)), bSelected ? Cyan : FLinearColor::White,
			X + 6 * Scale, Y + 2 * Scale, nullptr, FontScale);
		const FString State = !Target->IsAlive() ? TEXT("DOWN") : Target->HasStatus(TDCombat::BlockAttacks)
			? TEXT("INTERRUPTED") : Lab->Windups[Index] < .8f ? TEXT("CASTING")
			: FString::Printf(TEXT("Speed %.0f"), Target->GetStat(ETDStat::MoveSpeed));
		DrawText(State, Amber, X + 8 * Scale, Y + 20 * Scale, nullptr, FontScale);
	}

	DrawRect(Ink, 0, 0, Canvas->SizeX, 60 * Scale);
	DrawText(FString::Printf(TEXT("HP %.0f / 1000      AUTO %s      Interrupts %d      %s"),
		Lab->Tower->GetVitals().Health, Lab->bAutoAttack ? TEXT("ON") : TEXT("OFF"),
		Lab->Interrupts, *Lab->LastAction), Cyan, 18 * Scale, 8 * Scale, nullptr, FontScale);
	DrawText(TEXT("SPACE  Attack      TAB  Target      T  Auto attack      BACKSPACE  Reset      x = bleed stacks"),
		FLinearColor::White, 18 * Scale, 33 * Scale, nullptr, FontScale);

	const FName Commands[] = {TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R")};
	const TCHAR* Labels[] = {TEXT("Q   Sweep + heal"), Lab->Tower->HasStatus(TDKit::Charge) ? TEXT("W   ARMED") : TEXT("W   Arm next hit"), TEXT("E   Knock up"), TEXT("R   True hit")};
	for (int32 I = 0; I < 4; ++I)
	{
		const float CD = Lab->Tower->Cooldown(Commands[I]);
		const float X = (Canvas->SizeX - 704 * Scale) * .5f + 176 * I * Scale;
		const float Y = Canvas->SizeY - 70 * Scale;
		DrawRect(Ink, X, Y, 170 * Scale, 54 * Scale);
		DrawText(Labels[I], FLinearColor::White, X + 12 * Scale, Y + 6 * Scale, nullptr, FontScale);
		DrawText(CD > 0.f ? FString::Printf(TEXT("%.1f s"), CD) : TEXT("READY"), I == 2 ? Amber : Cyan,
			X + 12 * Scale, Y + 29 * Scale, nullptr, FontScale);
	}
}
