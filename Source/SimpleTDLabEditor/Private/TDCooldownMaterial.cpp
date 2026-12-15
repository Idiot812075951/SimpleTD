#include "Materials/Material.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionArctangent2.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionIf.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
	template<class T>
	T* AddNode(UMaterial* M, int32 X, int32 Y)
	{
		T* Node = NewObject<T>(M);
		M->GetExpressionCollection().AddExpression(Node);
		Node->MaterialExpressionEditorX = X;
		Node->MaterialExpressionEditorY = Y;
		return Node;
	}
}

// The angle falls from 1 to 0 clockwise, starting at twelve o'clock.
UMaterial* GetCooldownMaterial()
{
	const FString Path = TEXT("/Game/UI/M_SkillClock");
	if (FPackageName::DoesPackageExist(Path))
	{
		return LoadObject<UMaterial>(nullptr, TEXT("/Game/UI/M_SkillClock.M_SkillClock"));
	}
	UPackage* Package = CreatePackage(*Path);
	UMaterial* M = NewObject<UMaterial>(Package, TEXT("M_SkillClock"), RF_Standalone | RF_Public);
	M->MaterialDomain = MD_UI;
	M->BlendMode = BLEND_Translucent;
	M->SetShadingModel(MSM_Unlit);
	UMaterialExpressionTextureCoordinate* UV = AddNode<UMaterialExpressionTextureCoordinate>(M, -1780, 250);
	UMaterialExpressionSubtract* Center = AddNode<UMaterialExpressionSubtract>(M, -1560, 250);
	Center->A.Connect(0, UV);
	Center->ConstB = .5f;
	UMaterialExpressionComponentMask* X = AddNode<UMaterialExpressionComponentMask>(M, -1340, 135);
	UMaterialExpressionComponentMask* Y = AddNode<UMaterialExpressionComponentMask>(M, -1340, 345);
	X->Input.Connect(0, Center);
	Y->Input.Connect(0, Center);
	X->R = Y->G = true;
	X->G = X->A = X->B = Y->R = Y->A = Y->B = false;
	UMaterialExpressionArctangent2* Angle = AddNode<UMaterialExpressionArctangent2>(M, -1090, 250);
	Angle->Y.Connect(0, X);
	Angle->X.Connect(0, Y);
	UMaterialExpressionMultiply* Turns = AddNode<UMaterialExpressionMultiply>(M, -840, 250);
	Turns->A.Connect(0, Angle);
	Turns->ConstB = 1.f / UE_TWO_PI;
	UMaterialExpressionAdd* Phase = AddNode<UMaterialExpressionAdd>(M, -630, 250);
	Phase->A.Connect(0, Turns);
	Phase->ConstB = .5f;
	UMaterialExpressionScalarParameter* Fraction = AddNode<UMaterialExpressionScalarParameter>(M, -630, 45);
	Fraction->ParameterName = TEXT("Remaining");
	Fraction->DefaultValue = 0.f;
	UMaterialExpressionConstant* Dark = AddNode<UMaterialExpressionConstant>(M, -600, 430);
	Dark->R = .78f;
	UMaterialExpressionConstant* Clear = AddNode<UMaterialExpressionConstant>(M, -600, 560);
	Clear->R = 0.f;
	UMaterialExpressionIf* Mask = AddNode<UMaterialExpressionIf>(M, -310, 250);
	Mask->A.Connect(0, Fraction);
	Mask->B.Connect(0, Phase);
	Mask->AGreaterThanB.Connect(0, Dark);
	Mask->ALessThanB.Connect(0, Clear);
	Mask->AEqualsB.Connect(0, Clear);
	UMaterialExpressionConstant3Vector* Tint = AddNode<UMaterialExpressionConstant3Vector>(M, -340, -110);
	Tint->Constant = FLinearColor(.002f, .007f, .016f);
	M->GetEditorOnlyData()->EmissiveColor.Connect(0, Tint);
	M->GetEditorOnlyData()->Opacity.Connect(0, Mask);
	M->PostEditChange();
	FAssetRegistryModule::AssetCreated(M);
	M->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
	return UPackage::SavePackage(Package, M, *File, Args) ? M : nullptr;
}
