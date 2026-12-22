#include "Game/LowPolyStage.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace LowPolyStage
{
	FVector ToVector(const rs::Vec3& V) { return FVector(V.x, V.y, V.z); }

	FLinearColor ToLinear(uint32 Color)
	{
		return FLinearColor(FColor(static_cast<uint8>(Color >> 16), static_cast<uint8>(Color >> 8), static_cast<uint8>(Color)));
	}

	/** Couleurs dans leur ordre d'apparition : l'indice est celui de la section de maillage. */
	TArray<uint32> Palette(const rs::Mesh& Mesh)
	{
		TArray<uint32> Colors;
		for (const rs::Tri& Tri : Mesh.tris)
		{
			Colors.AddUnique(Tri.color);
		}
		return Colors;
	}
}

ALowPolyStage::ALowPolyStage()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Ground = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(RootComponent);
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const auto MakeLight = [this](const TCHAR* Name, const FVector& Direction, float Intensity, bool bShadows, int32 Priority)
	{
		UDirectionalLightComponent* Light = CreateDefaultSubobject<UDirectionalLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeRotation(Direction.Rotation());
		Light->SetIntensity(Intensity);
		Light->SetCastShadows(bShadows);
		Light->ForwardShadingPriority = Priority;
		return Light;
	};
	Sun = MakeLight(TEXT("Sun"), FVector(0.45, 0.35, -0.82), 3.2f, true, 2);
	Fill = MakeLight(TEXT("Fill"), FVector(-0.6, -0.5, -0.4), 0.8f, false, 1);
	Front = MakeLight(TEXT("Front"), FVector(0.7, 0.0, -0.7), 0.9f, false, 0);

	// Brouillard presque uniforme en hauteur : le ciel prend toute sa couleur, l'arène reste nette.
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.03f);
	Fog->SetFogHeightFalloff(0.001f);
	Fog->SetStartDistance(2400.f);
	Fog->SetFogMaxOpacity(1.f);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Material.Object;
}

UMaterialInterface* ALowPolyStage::MaterialFor(uint32 Color)
{
	TObjectPtr<UMaterialInstanceDynamic>& Slot = Materials.FindOrAdd(static_cast<int32>(Color));
	if (!Slot)
	{
		Slot = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Slot->SetVectorParameterValue(TEXT("Color"), LowPolyStage::ToLinear(Color));
	}
	return Slot;
}

void ALowPolyStage::BuildSections(UProceduralMeshComponent* Component, const rs::Mesh& Mesh)
{
	const TArray<uint32> Colors = LowPolyStage::Palette(Mesh);
	TArray<TArray<FVector>> Vertices, Normals;
	Vertices.SetNum(Colors.Num());
	Normals.SetNum(Colors.Num());
	for (const rs::Tri& Tri : Mesh.tris)
	{
		const int32 Section = Colors.IndexOfByKey(Tri.color);
		const FVector Normal = LowPolyStage::ToVector((Tri.b - Tri.a).Cross(Tri.c - Tri.a).Norm());
		// Unreal attend l'ordre inverse : la face visible est celle parcourue dans le sens horaire.
		Vertices[Section].Append({LowPolyStage::ToVector(Tri.a), LowPolyStage::ToVector(Tri.c), LowPolyStage::ToVector(Tri.b)});
		Normals[Section].Append({Normal, Normal, Normal});
	}
	Component->ClearAllMeshSections();
	for (int32 Section = 0; Section < Colors.Num(); ++Section)
	{
		TArray<int32> Triangles;
		Triangles.Reserve(Vertices[Section].Num());
		for (int32 Index = 0; Index < Vertices[Section].Num(); ++Index)
		{
			Triangles.Add(Index);
		}
		Component->CreateMeshSection_LinearColor(Section, Vertices[Section], Triangles, Normals[Section], TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	}
	Paint(Component, Mesh, false);
}

void ALowPolyStage::Paint(UProceduralMeshComponent* Component, const rs::Mesh& Mesh, bool bFlash)
{
	const TArray<uint32> Colors = LowPolyStage::Palette(Mesh);
	for (int32 Section = 0; Section < Colors.Num(); ++Section)
	{
		Component->SetMaterial(Section, MaterialFor(bFlash ? 0xffffffu : Colors[Section]));
	}
}

UProceduralMeshComponent* ALowPolyStage::Acquire(const rs::Mesh& Mesh)
{
	if (TArray<UProceduralMeshComponent*>* Pool = Free.Find(&Mesh); Pool && Pool->Num() > 0)
	{
		return Pool->Pop();
	}
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(this);
	Component->SetupAttachment(RootComponent);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->RegisterComponent();
	BuildSections(Component, Mesh);
	Parts.Add(Component);
	return Component;
}

void ALowPolyStage::ShowWorld(const rs::World& World)
{
	BuildSections(Ground, rs::SceneBuilder::WorldMesh(World, World.Layout()));
	Sun->SetLightColor(LowPolyStage::ToLinear(World.light));
	Fill->SetLightColor(LowPolyStage::ToLinear(World.fog));
	Fog->SetFogInscatteringColor(LowPolyStage::ToLinear(World.fog));
}

void ALowPolyStage::Sync(const std::vector<rs::SceneItem>& Items)
{
	++Frame;
	for (const rs::SceneItem& Item : Items)
	{
		FPart& Part = Active.FindOrAdd(Item.id);
		if (Part.Mesh != Item.mesh)
		{
			if (Part.Component)
			{
				if (Part.bFlash)
				{
					Paint(Part.Component, *Part.Mesh, false);
				}
				Part.Component->SetVisibility(false);
				Free.FindOrAdd(Part.Mesh).Add(Part.Component);
			}
			Part.Component = Acquire(*Item.mesh);
			Part.Mesh = Item.mesh;
			Part.bFlash = false;
			Part.Component->SetCastShadow(Item.shadow);
			Part.Component->SetVisibility(true);
		}
		Part.Frame = Frame;
		if (Part.bFlash != Item.flash)
		{
			Part.bFlash = Item.flash;
			Paint(Part.Component, *Part.Mesh, Part.bFlash);
		}
		const FRotator Rotation(FMath::RadiansToDegrees(Item.pitch), FMath::RadiansToDegrees(Item.yaw), 0.f);
		Part.Component->SetRelativeTransform(FTransform(Rotation, LowPolyStage::ToVector(Item.pos), LowPolyStage::ToVector(Item.scale)));
	}
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		FPart& Part = It.Value();
		if (Part.Frame == Frame)
		{
			continue;
		}
		if (Part.bFlash)
		{
			Paint(Part.Component, *Part.Mesh, false);
		}
		Part.Component->SetVisibility(false);
		Free.FindOrAdd(Part.Mesh).Add(Part.Component);
		It.RemoveCurrent();
	}
}
