#include "Game/LowPolyStage.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshAttributes.h"
#include "UObject/ConstructorHelpers.h"

namespace LowPolyStage
{
	FVector ToVector(const rs::Vec3& V) { return FVector(V.x, V.y, V.z); }

	FLinearColor ToLinear(uint32 Color)
	{
		return FLinearColor(FColor(static_cast<uint8>(Color >> 16), static_cast<uint8>(Color >> 8), static_cast<uint8>(Color)));
	}

	/** Selon la cible (éditeur ou jeu empaqueté), ce nom n'existe pas toujours : il n'est rempli que s'il est là. */
	template <typename MaterialType>
	void SetImportedSlot(MaterialType& Material, const FName& Slot)
	{
		if constexpr (requires { Material.ImportedMaterialSlotName; })
		{
			Material.ImportedMaterialSlotName = Slot;
		}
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
	// La caméra ne voit guère plus loin : des ombres plus nettes, pour deux passes au lieu de quatre.
	Sun->SetDynamicShadowDistanceMovableLight(4500.f);
	Sun->SetDynamicShadowCascades(2);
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

void ALowPolyStage::BuildGround(const rs::Mesh& Mesh)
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
	Ground->ClearAllMeshSections();
	for (int32 Section = 0; Section < Colors.Num(); ++Section)
	{
		TArray<int32> Triangles;
		Triangles.Reserve(Vertices[Section].Num());
		for (int32 Index = 0; Index < Vertices[Section].Num(); ++Index)
		{
			Triangles.Add(Index);
		}
		Ground->CreateMeshSection_LinearColor(Section, Vertices[Section], Triangles, Normals[Section], TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		Ground->SetMaterial(Section, MaterialFor(Colors[Section]));
	}
}

UStaticMesh* ALowPolyStage::BuildMesh(const rs::Mesh& Mesh, bool bWhite)
{
	TArray<uint32> Colors;
	if (bWhite)
	{
		Colors.Add(0xffffffu);
	}
	else
	{
		Colors = LowPolyStage::Palette(Mesh);
	}

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	const int32 Count = static_cast<int32>(Mesh.tris.size());
	Description.ReserveNewVertices(Count * 3);
	Description.ReserveNewVertexInstances(Count * 3);
	Description.ReserveNewTriangles(Count);
	const TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	const TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	const TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	const TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	const TPolygonGroupAttributesRef<FName> Slots = Attributes.GetPolygonGroupMaterialSlotNames();

	UStaticMesh* Result = NewObject<UStaticMesh>(this);
	TArray<FPolygonGroupID> Groups;
	for (int32 Index = 0; Index < Colors.Num(); ++Index)
	{
		const FName Slot(*FString::Printf(TEXT("Color%d"), Index));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		Slots[Group] = Slot;
		Groups.Add(Group);
		FStaticMaterial Material(MaterialFor(Colors[Index]), Slot);
		LowPolyStage::SetImportedSlot(Material, Slot);
		Result->GetStaticMaterials().Add(Material);
	}
	for (const rs::Tri& Tri : Mesh.tris)
	{
		const rs::Vec3 Area = (Tri.b - Tri.a).Cross(Tri.c - Tri.a);
		if (Area.Dot(Area) < 1e-14f)
		{
			continue; // triangle réduit à une ligne
		}
		const rs::Vec3 Normal = Area.Norm();
		const rs::Vec3 Tangent = (Tri.b - Tri.a).Norm();
		TArray<FVertexInstanceID> Corners;
		// Même ordre inversé que pour le sol.
		for (const rs::Vec3& Corner : {Tri.a, Tri.c, Tri.b})
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = FVector3f(Corner.x, Corner.y, Corner.z);
			const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
			Normals[Instance] = FVector3f(Normal.x, Normal.y, Normal.z);
			Tangents[Instance] = FVector3f(Tangent.x, Tangent.y, Tangent.z);
			Signs[Instance] = 1.f;
			Corners.Add(Instance);
		}
		Description.CreateTriangle(Groups[bWhite ? 0 : Colors.IndexOfByKey(Tri.color)], Corners);
	}

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bMarkPackageDirty = false;
	Params.bFastBuild = true; // seule voie possible dans un jeu packagé
	TArray<const FMeshDescription*> Levels;
	Levels.Add(&Description);
	Result->BuildFromMeshDescriptions(Levels, Params);
	Meshes.Add(Result);
	return Result;
}

UStaticMesh* ALowPolyStage::MeshFor(const rs::Mesh& Mesh, bool bWhite)
{
	FModel& Model = Models.FindOrAdd(&Mesh);
	UStaticMesh*& Slot = bWhite ? Model.White : Model.Normal;
	if (!Slot)
	{
		Slot = BuildMesh(Mesh, bWhite);
	}
	return Slot;
}

UStaticMeshComponent* ALowPolyStage::Acquire(const rs::Mesh& Mesh)
{
	UStaticMesh* Shared = MeshFor(Mesh, false);
	FModel& Model = Models.FindOrAdd(&Mesh);
	if (Model.Free.Num() > 0)
	{
		return Model.Free.Pop();
	}
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
	Component->SetupAttachment(RootComponent);
	Component->SetMobility(EComponentMobility::Movable);
	// Les règles gèrent seules les contacts : rien à calculer pour la physique ni la navigation.
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetReceivesDecals(false);
	Component->SetStaticMesh(Shared);
	Component->RegisterComponent();
	Parts.Add(Component);
	return Component;
}

void ALowPolyStage::Release(const FPart& Part)
{
	Part.Component->SetVisibility(false);
	if (Part.bFlash)
	{
		Part.Component->SetStaticMesh(MeshFor(*Part.Mesh, false));
	}
	Models.FindOrAdd(Part.Mesh).Free.Add(Part.Component);
}

void ALowPolyStage::ShowWorld(const rs::World& World)
{
	BuildGround(rs::SceneBuilder::WorldMesh(World, World.Layout()));
	Sun->SetLightColor(LowPolyStage::ToLinear(World.light));
	Fill->SetLightColor(LowPolyStage::ToLinear(World.fog));
	Fog->SetFogInscatteringColor(LowPolyStage::ToLinear(World.fog));
}

void ALowPolyStage::Prepare(const std::vector<const rs::Mesh*>& InMeshes)
{
	Queue = InMeshes;
}

void ALowPolyStage::Sync(const std::vector<rs::SceneItem>& Items)
{
	++Frame;
	if (!Queue.empty())
	{
		MeshFor(*Queue.back(), false);
		Queue.pop_back();
	}
	for (const rs::SceneItem& Item : Items)
	{
		FPart& Part = Active.FindOrAdd(Item.id);
		const bool bNew = Part.Mesh != Item.mesh;
		if (bNew)
		{
			if (Part.Component)
			{
				Release(Part);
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
			Part.Component->SetStaticMesh(MeshFor(*Part.Mesh, Part.bFlash));
		}
		const auto Same = [](const rs::Vec3& A, const rs::Vec3& B) { return A.x == B.x && A.y == B.y && A.z == B.z; };
		if (!bNew && Same(Part.Pos, Item.pos) && Same(Part.Scale, Item.scale) && Part.Yaw == Item.yaw && Part.Pitch == Item.pitch)
		{
			continue;
		}
		Part.Pos = Item.pos;
		Part.Scale = Item.scale;
		Part.Yaw = Item.yaw;
		Part.Pitch = Item.pitch;
		const FRotator Rotation(FMath::RadiansToDegrees(Item.pitch), FMath::RadiansToDegrees(Item.yaw), 0.f);
		Part.Component->SetRelativeTransform(FTransform(Rotation, LowPolyStage::ToVector(Item.pos), LowPolyStage::ToVector(Item.scale)));
	}
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		if (It.Value().Frame != Frame)
		{
			Release(It.Value());
			It.RemoveCurrent();
		}
	}
}
