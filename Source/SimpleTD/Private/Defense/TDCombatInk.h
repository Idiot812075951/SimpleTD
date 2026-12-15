#pragma once

#include "CoreMinimal.h"

namespace TDVisual
{
	// A single two-sided section keeps ground arcs and ribbons in one draw.
	struct FInk
	{
		TArray<FVector> Points;
		TArray<int32> Triangles;
		TArray<FLinearColor> Colors;
		FVector Right;
		FVector Up;
		FVector View;

		void Quad(FVector A, FVector B, FVector C, FVector D, FLinearColor Inner, FLinearColor Outer)
		{
			const int32 N = Points.Num();
			Points.Append({A,B,C,D});
			Colors.Append({Inner,Inner,Outer,Outer});
			Triangles.Append({N,N+1,N+2,N,N+2,N+3});
		}

		void Beam(FVector A, FVector B, double Width, FLinearColor Color)
		{
			const FVector N = FVector::CrossProduct(B-A, View).GetSafeNormal() * Width;
			Quad(A-N,B-N*.55,B+N*.55,A+N,Color,Color);
		}

		void Glint(FVector P, double Size, FLinearColor Color)
		{
			const FVector X = Right * Size, Z = Up * Size;
			Quad(P-X, P+Z*.14, P+X, P-Z*.14, Color, Color);
			Quad(P-Z, P-X*.12, P+Z, P+X*.12, Color, Color);
		}

		void Arc(FVector P, double Radius, double Width, FLinearColor Color,
			double Angle=0., double Length=UE_TWO_PI, double Rise=0.)
		{
			const int32 Steps = FMath::Max(6, FMath::CeilToInt(FMath::Abs(Length) * 15.));
			FVector Last = P, Rim = P;
			for (int32 I=0; I<=Steps; ++I)
			{
				const double U = double(I)/Steps;
				const double A = Angle + Length*U;
				const FVector D(FMath::Cos(A),FMath::Sin(A),0.);
				const FVector Tip = P + D*Radius + FVector::UpVector*(Rise*U);
				const FVector In = Tip - D*Width;
				if (I > 0)
				{
					Quad(Last,In,Tip,Rim,Color*.045f,Color);
				}
				Last = In;
				Rim = Tip;
			}
		}
	};
}
