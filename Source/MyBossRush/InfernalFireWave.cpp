#include "InfernalLord.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

void AInfernalLord::HideWavesFrom(int32 First)
{
	for (int32 I = First; I < WaveMeshes.Num(); ++I)
		if (IsValid(WaveMeshes[I])) WaveMeshes[I]->SetVisibility(false);
}

void AInfernalLord::DrawWave(int32 Index, FVector Center, FRotator Rotation, float Width)
{
	if (Index == WaveMeshes.Num())
	{
		auto* Mesh = NewObject<UProceduralMeshComponent>(this);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetMaterial(0, WaveMaterial);
		Mesh->RegisterComponent();
		WaveMeshes.Add(Mesh);
	}
	UProceduralMeshComponent* Mesh = WaveMeshes[Index];
	Mesh->SetWorldLocationAndRotation(Center, Rotation);
	Mesh->SetVisibility(true);

	// A cross-section from the trailing foot over the breaking lip and down to the leading foot.
	constexpr int32 Steps = 128;
	constexpr int32 Rows = 12;
	const bool bBuild = Mesh->GetNumSections() == 0;
	TArray<FVector> Points;
	TArray<FColor> Heat;
	TArray<int32> Faces;
	Points.Reserve((Steps+1)*Rows + Steps*7);
	Heat.Reserve(Points.Max());
	const float T = FlameClock + Index*1.73f;
	auto Vertex = [&](float X, float Y, float Z, FColor Color)
	{
		Points.Emplace(X, FMath::Clamp(Y, -Width*.5f, Width*.5f), Z);
		Heat.Add(Color);
	};
	auto Triangle = [&](int32 A, int32 B, int32 C)
	{
		if (bBuild) { Faces.Add(A); Faces.Add(B); Faces.Add(C); }
	};
	for (int32 I = 0; I <= Steps; ++I)
	{
		const float Y = Width*(float(I)/Steps-.5f);
		const float Swell = FMath::Sin(Y*.018f-T*3.1f);
		const float Flick = FMath::Sin(Y*.083f+T*9.f);
		const float H = WaveHeight*(.92f+.09f*Swell+.055f*Flick+.04f*FMath::Sin(Y*.046f-T*6));
		const float Curl = CrestCurl*(.87f+.13f*Swell);
		const float Hot = H*(.32f+.14f*Flick+.09f*FMath::Sin(T*8+Y*.052f));
		const FColor Core(255,190,5), Gold(255,105,1), Red(202,11,0);
		Vertex(-30,Y,-5,Red);
		Vertex(-29,Y,6,Core);
		Vertex(-25,Y,Hot,Gold);
		Vertex(-21,Y,H*.65f,Red);
		Vertex(-9,Y,H*.91f,FColor(255,56,0));
		Vertex(Curl*.44f,Y,H,Gold);
		Vertex(Curl,Y,H*.89f,Core);
		Vertex(Curl*.88f,Y,H*.73f,FColor(255,61,0));
		Vertex(Curl*.51f,Y,H*.80f,Red);
		Vertex(3,Y,Hot,Gold);
		Vertex(28,Y,6,Core);
		Vertex(30,Y,-5,Red);
		if (I > 0)
		{
			for (int32 J = 0; J < Rows-1; ++J)
			{
				const int32 A = (I-1)*Rows + J, B = A+Rows;
				Triangle(A,B,A+1);
				Triangle(A+1,B,B+1);
			}
		}
	}
	// Close the cut ends by the safe lane, preserving the concave curl.
	for (const int32 Base : {0, Steps*Rows})
	{
		Triangle(Base+5,Base+6,Base+8);
		Triangle(Base+6,Base+7,Base+8);
		Triangle(Base+4,Base+5,Base+8);
		for (int32 J=0; J<4; ++J) Triangle(Base+J,Base+J+1,Base+9);
		Triangle(Base+4,Base+8,Base+9);
		Triangle(Base,Base+9,Base+10);
		Triangle(Base,Base+10,Base+11);
	}
	// Flame ribbons and sparks share the surface's draw call. No emitters or dynamic lights.
	for (int32 I=0; I<Steps; ++I)
	{
		const FVector Root = Points[I*Rows+5];
		const float Seed = I*13.73f;
		const float Sway = FMath::Sin(T*7+Seed);
		const float L = WaveHeight*(.18f+.12f*Sway+.09f*FMath::Cos(Seed));
		const float Y = Root.Y, Z = Root.Z, X = Root.X;
		const int32 A = Points.Num();
		Vertex(X-9,Y-19,Z-17,FColor(255,49,0));
		Vertex(X+5,Y+22,Z-20,FColor(255,102,0));
		Vertex(X+8,Y+Sway*13,Z+L*.46f,FColor(255,176,4));
		Vertex(X+19,Y+Sway*24,Z+L,FColor(255,45,0));
		Triangle(A,A+1,A+2);
		Triangle(A,A+2,A+3);

		const float Life = FMath::Frac(Seed+T*1.28f);
		const float Size = 3.2f*(1-Life);
		const FVector P = Root + FVector(18-76*Life, Sway*26, 15+Life*93);
		const FColor Spark(255,145,9);
		Vertex(P.X,P.Y-Size,P.Z,Spark);
		Vertex(P.X,P.Y+Size,P.Z,Spark);
		Vertex(P.X-Size,P.Y,P.Z+Size*4,Spark);
		Triangle(A+4,A+5,A+6);
	}
	if (bBuild) Mesh->CreateMeshSection(0,Points,Faces,{}, {},Heat,{},false);
	else Mesh->UpdateMeshSection(0,Points,{}, {},Heat,{});
}
