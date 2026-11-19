// Copyright 2026, StrangeDS. All Rights Reserved.

#include "VFDMSteppableComponent.h"

#include "Engine/World.h"
#include "Runtime/Launch/Resources/Version.h"

#include "VFLog.h"
#include "VFStepsRecorderWorldSubsystem.h"
#include "VFGeometryFunctions.h"

UVFDMSteppableComponent::UVFDMSteppableComponent(const FObjectInitializer &ObjectInitializer)
    : UVFDynamicMeshComponent(ObjectInitializer)
{
}

void UVFDMSteppableComponent::BeginPlay()
{
    Super::BeginPlay();

    LocalPool = NewObject<UDynamicMeshPool>(this);
}

void UVFDMSteppableComponent::Init(UPrimitiveComponent *Source)
{
    Super::Init(Source);

    Steps.Reserve(200);
    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::Init,
            nullptr,
            UVFGeometryFunctions::IsEditorCreated(this)
                ? StepsRecorder->GetTimeOfMin()
                : StepsRecorder->GetTime()});
        StepsRecorder->RegisterTickable(this);
    }
}

void UVFDMSteppableComponent::Clear()
{
    // For already in the pool, GetWorld() returns nullptr, hence this layer of protection is necessary.
    if (auto World = GetWorld())
    {
        if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
        {
            if (StepsRecorder->IsTickableRegistered(this))
                StepsRecorder->UnregisterTickable(this);
        }
    }
    Steps.Reset();
    LocalPool->ReturnAllMeshes();

    Super::Clear();
}

void UVFDMSteppableComponent::SetEnabled(bool Enabled)
{
    Super::SetEnabled(Enabled);

    if (!Props.bSimulatePhysicsRecorder)
        return;

    auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(
        this,
        EVFStepsRecorderSubsystemCheckMode::InGameWorld);
    if (!IsValid(StepsRecorder))
        return;

    if (Enabled)
    {
        StepsRecorder->RecordTransform(this, StaticClass()->GetName());
    }
    else
    {
        if (StepsRecorder->IsTransformRecorded(this, StaticClass()->GetName()))
            StepsRecorder->UnrecordTransform(this, StaticClass()->GetName());
    }
}

UDynamicMesh *UVFDMSteppableComponent::RequestACopiedMesh()
{
    auto CopyiedMesh = LocalPool->RequestMesh();
    CopyiedMesh->SetMesh(MeshObject->GetMeshRef());
    return CopyiedMesh;
}

void UVFDMSteppableComponent::CopyMeshFromComponent(UPrimitiveComponent *Source)
{
    Super::CopyMeshFromComponent(Source);

    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::CopyMeshFromComponent,
            nullptr,
            StepsRecorder->Time});
    }
}

void UVFDMSteppableComponent::ReplaceMeshForComponent(UPrimitiveComponent *Source)
{
    Super::ReplaceMeshForComponent(Source);

    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::ReplaceMeshForComponent,
            nullptr,
            StepsRecorder->Time});
    }
}

void UVFDMSteppableComponent::IntersectMeshWithDMComp(UDynamicMeshComponent *Tool)
{
    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::IntersectMeshWithDMComp,
            RequestACopiedMesh(),
            StepsRecorder->Time});
    }

    Super::IntersectMeshWithDMComp(Tool);
}

void UVFDMSteppableComponent::SubtractMeshWithDMComp(UDynamicMeshComponent *Tool)
{
    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::SubtractMeshWithDMComp,
            RequestACopiedMesh(),
            StepsRecorder->Time});
    }

    Super::SubtractMeshWithDMComp(Tool);
}

void UVFDMSteppableComponent::UnionMeshWithDMComp(UDynamicMeshComponent *Tool)
{
    if (auto StepsRecorder = UVFStepsRecorderWorldSubsystem::GetStepsRecorder(this))
    {
        Steps.Add(FVFDMCompStep{
            UVFDMCompStepOperation::UnionMeshWithDMComp,
            RequestACopiedMesh(),
            StepsRecorder->Time});
    }

    Super::UnionMeshWithDMComp(Tool);
}

void UVFDMSteppableComponent::TickBackward_Implementation(float Time)
{
    while (!Steps.IsEmpty())
    {
        auto &StepInfo = Steps.Last();
        if (StepInfo.Time < Time)
            break;

        switch (StepInfo.Operation)
        {
        case UVFDMCompStepOperation::Init:
        {
            auto Actor = GetOwner();
            bool NeedToDestroyActor = false;
            if (GetSourceVFDMComp())
            {
                TInlineComponentArray<UVFDMSteppableComponent *> VFDMComps(Actor);
                Actor->GetComponents<UVFDMSteppableComponent>(VFDMComps);
                NeedToDestroyActor = VFDMComps.Num() == 1;
            }

            DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
            UnregisterComponent();
            Actor->RemoveInstanceComponent(this);
            Clear();

            if (!UVFGeometryFunctions::IsEditorCreated(this))
            {
                if (!UVFGeometryFunctions::ReturnVFDMComp(this))
                {
                    VF_LOG(Error, TEXT("%s: fails to ReturnComp."), ANSI_TO_TCHAR(__FUNCTION__));
                }
            }

            if (NeedToDestroyActor)
            {
                Actor->Destroy();
            }
            return;
        }
        case UVFDMCompStepOperation::CopyMeshFromComponent:
        {
            break;
        }
        case UVFDMCompStepOperation::ReplaceMeshForComponent:
        {
            SetEnabled(false);
            RestoreSourceComponent();
            break;
        }
        case UVFDMCompStepOperation::IntersectMeshWithDMComp:
        case UVFDMCompStepOperation::SubtractMeshWithDMComp:
        case UVFDMCompStepOperation::UnionMeshWithDMComp:
        {
            MeshObject->SetMesh(StepInfo.Mesh->GetMeshRef());
            UpdateSimpleCollision();
            break;
        }
        default:
            break;
        }
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
        Steps.Pop(EAllowShrinking::No);
#else
        Steps.Pop(false);
#endif
    }
}