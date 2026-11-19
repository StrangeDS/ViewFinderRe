// Copyright 2026, StrangeDS. All Rights Reserved.

#include "VFPhotoDecal.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Components/DecalComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "VFLog.h"
#include "VFPhotoCaptureComponent.h"
#include "VFViewFrustumComponent.h"
#include "VFPhotoDecalDeveloperSettings.h"
#include "VFHelperComponent.h"

AVFPhotoDecal::AVFPhotoDecal()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));

    CaptureRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CaptureRoot"));
    CaptureRoot->SetupAttachment(RootComponent);

    CaptureOfDecal = CreateDefaultSubobject<UVFPhotoCaptureComponent>(TEXT("CaptureOfDecal"));
    CaptureOfDecal->SetupAttachment(CaptureRoot);
    CaptureOfDecal->CaptureSource = ESceneCaptureSource::SCS_SceneColorSceneDepth;

    CaptureOfDepth = CreateDefaultSubobject<UVFPhotoCaptureComponent>(TEXT("CaptureOfDepth"));
    CaptureOfDepth->SetupAttachment(CaptureRoot);
    CaptureOfDepth->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
    CaptureOfDepth->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;

    ViewFrustum = CreateDefaultSubobject<UVFViewFrustumComponent>(TEXT("ViewFrustum"));
    ViewFrustum->SetupAttachment(CaptureRoot);

    Decal = CreateDefaultSubobject<UDecalComponent>(TEXT("Decal"));
    Decal->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialSelector(
        TEXT("/ViewFinderRe/Materials/Decal/MI_Decal_Photolize.MI_Decal_Photolize"));
    Material = MaterialSelector.Object;
    Decal->SetDecalMaterial(Material);
    Decal->SetHiddenInGame(true);

    Helper = CreateDefaultSubobject<UVFHelperComponent>("Helper");
    Helper->ShowInPhotoRule = FVFShowInPhotoRule::OriginalOnly;
    Helper->bCanBeTakenInPhoto = false;
    Helper->bCanBePlacedByPhoto = false;
}

void AVFPhotoDecal::OnConstruction(const FTransform &Transform)
{
    Super::OnConstruction(Transform);

    CaptureOfDecal->FOVAngle = ViewAngle;
    CaptureOfDecal->CustomNearClippingPlane = StartDis;
    CaptureOfDecal->MaxViewDistanceOverride = EndDis;
    CaptureOfDepth->FOVAngle = ViewAngle;
    CaptureOfDepth->CustomNearClippingPlane = StartDis;
    CaptureOfDepth->MaxViewDistanceOverride = EndDis;
    CaptureOfDepth->TargetWidth = CaptureOfDecal->TargetWidth;
    CaptureOfDepth->TargetHeight = CaptureOfDecal->TargetHeight;
    AspectRatio = CaptureOfDecal->GetTargetAspectRatio();
    ViewFrustum->RegenerateViewFrustum(ViewAngle, AspectRatio, StartDis, EndDis);
    FVector Scale = Decal->GetRelativeScale3D();
    Decal->SetRelativeScale3D(FVector(Scale.X, Scale.Y, Scale.Y / AspectRatio));
    Decal->SetRelativeRotation(FRotator::ZeroRotator);
    Decal->SetRelativeLocation(FVector(FMath::Abs(Decal->GetRelativeLocation().X), 0.f, 0.f));
}

void AVFPhotoDecal::UpdateMaterialParams()
{
    GetMaterialInstance();

    MaterialInstance->SetVectorParameterValue(TEXT("CameraPosition"), CaptureRoot->GetComponentLocation());
    MaterialInstance->SetVectorParameterValue(TEXT("CameraFacing"), CaptureRoot->GetComponentRotation().Vector());
    MaterialInstance->SetVectorParameterValue(TEXT("DecalSize"), Decal->DecalSize);
    MaterialInstance->SetScalarParameterValue(TEXT("FOVAngle"), ViewAngle);
    MaterialInstance->SetScalarParameterValue(TEXT("AspectRatio"), AspectRatio);
    MaterialInstance->SetScalarParameterValue(TEXT("DecalStart"), StartDis);
    MaterialInstance->SetScalarParameterValue(TEXT("EndDis"), EndDis);
    MaterialInstance->SetScalarParameterValue(TEXT("LightFix"),
                                              GetDefault<UVFPhotoDecalDeveloperSettings>()->PhotoDecalLightFix);

    if (CaptureOfDecal->TextureTarget)
        MaterialInstance->SetTextureParameterValue(TEXT("Texture"), CaptureOfDecal->TextureTarget);
    if (CaptureOfDepth->TextureTarget)
        MaterialInstance->SetTextureParameterValue(TEXT("TextureOfDepth"), CaptureOfDepth->TextureTarget);
}

void AVFPhotoDecal::DrawDecal()
{
    if (bOnlyCatchManagedActors)
    {
        CaptureOfDecal->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        CaptureOfDecal->ShowOnlyActors = ManagedActors;
    }
    else
    {
        CaptureOfDecal->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
        CaptureOfDecal->ShowOnlyActors.Reset();
    }

    CaptureOfDecal->CaptureScene();
}

void AVFPhotoDecal::DrawSceneDepth()
{
    CaptureOfDepth->CaptureScene();
}

void AVFPhotoDecal::ReplaceWithDecal_Implementation(bool bUpdateRT)
{
    if (bReplacing)
        return;

    TRACE_CPUPROFILER_EVENT_SCOPE(ReplaceWithDecal_Implementation);
    bReplacing = true;
    UpdateMaterialParams();
    if (bUpdateRT)
        DrawDecal();
    SetDecalEnabled(bReplacing);
    if (bUpdateRT)
        DrawSceneDepth();

    OnReplace.Broadcast();
}

#if WITH_EDITOR
void AVFPhotoDecal::ReplaceWithDecalInEditor()
{
    ReplaceWithDecal();
}
#endif

void AVFPhotoDecal::RestoreWithActors_Implementation()
{
    if (!bReplacing)
        return;

    bReplacing = false;
    SetDecalEnabled(bReplacing);

    OnRestore.Broadcast();
}

void AVFPhotoDecal::SetDecalEnabled(bool Enabled)
{
    Decal->SetHiddenInGame(!Enabled);
    SetManagedActorsEnabled(!Enabled);
}

void AVFPhotoDecal::SetManagedActorsEnabled(bool Enabled)
{
    if (ManagedActors.IsEmpty())
    {
        VF_LOG(Warning, TEXT("%s: No Actors has been managed."), ANSI_TO_TCHAR(__FUNCTION__));
    }

    if (!Enabled)
    {
        PropsMap.Reset();
    }

    for (auto &Actor : ManagedActors)
    {
        if (!IsValid(Actor))
        {
            VF_LOG(Error, TEXT("%s: Invalid Actor in ManagedActors in %s."),
                   ANSI_TO_TCHAR(__FUNCTION__), *GetOutermostObject()->GetName());
            continue;
        }
        Actor->SetActorHiddenInGame(!Enabled);
        Actor->SetActorEnableCollision(Enabled);

        if (!Enabled)
        {
            TArray<UPrimitiveComponent *> Comps;
            Actor->GetComponents<UPrimitiveComponent>(Comps, false);
            for (auto Comp : Comps)
            {
                FVFPhotoDecalRecordProps Props{
                    Comp->BodyInstance.bSimulatePhysics,
                    Comp->IsGravityEnabled()};
                PropsMap.Add(Comp, Props);
                Comp->SetSimulatePhysics(false);
                Comp->BodyInstance.bEnableGravity = false;
            }
        }
    }

    if (Enabled)
    {
        for (auto &[Comp, Props] : PropsMap)
        {
            if (ensureMsgf(IsValid(Comp), TEXT("%s Invalid Comp."), ANSI_TO_TCHAR(__FUNCTION__)))
            {
                Comp->SetSimulatePhysics(Props.bSimulatePhysics);
                Comp->BodyInstance.bEnableGravity = Props.bGravity;
            }
        }
    }
}

#if WITH_EDITOR
#include "Kismet/KismetSystemLibrary.h"

void AVFPhotoDecal::RecollectActorsWithFrustum()
{
    UKismetSystemLibrary::ComponentOverlapActors(
        ViewFrustum,
        ViewFrustum->GetComponentToWorld(),
        {},
        AActor::StaticClass(),
        {this},
        ManagedActors);
}
#endif

UMaterialInstanceDynamic *AVFPhotoDecal::GetMaterialInstance_Implementation()
{
    if (!IsValid(MaterialInstance))
        MaterialInstance = Decal->CreateDynamicMaterialInstance();
    return MaterialInstance;
}

UVFHelperComponent *AVFPhotoDecal::GetHelper_Implementation()
{
    return Helper;
}