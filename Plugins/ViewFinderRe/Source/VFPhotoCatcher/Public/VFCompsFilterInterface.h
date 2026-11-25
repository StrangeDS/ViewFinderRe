// Copyright 2026, StrangeDS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "GameFramework/Actor.h"
#include "Components/PrimitiveComponent.h"

#include "VFCompsFilterInterface.generated.h"

UINTERFACE(MinimalAPI)
class UVFCompsFilterInterface : public UInterface
{
	GENERATED_BODY()
};

class VFPHOTOCATCHER_API IVFCompsFilterInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "ViewFinder")
	bool Reinitialize();
	virtual bool Reinitialize_Implementation();

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "ViewFinder")
	TArray<UPrimitiveComponent *> FilterComps(
		const TArray<UPrimitiveComponent *> &Comps);
	virtual TArray<UPrimitiveComponent *> FilterComps_Implementation(
		const TArray<UPrimitiveComponent *> &Comps);
};

// Its priority is higher than the ActorsToIgnore of PhotoCatcher instance.
USTRUCT(BlueprintType)
struct FVFCompsFilterWithClassConfig
{
	GENERATED_BODY()

	/*
	Component type to overlap with.
	ComponentTypeToOverlap is a superset of the set ComponentTypesToIgnore.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<UPrimitiveComponent> ComponentTypeToOverlap =
		UPrimitiveComponent::StaticClass();

	/*
	Component types to ignore.
	ComponentTypeToOverlap is a superset of the set ComponentTypesToIgnore.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSet<TSoftClassPtr<UPrimitiveComponent>> ComponentTypesToIgnore{};

	/*
	Actor type to overlap with.
	ActorTypeToOverlap is a superset of the set ActorTypesToIgnore.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<AActor> ActorTypeToOverlap = AActor::StaticClass();

	/*
	Actor types to ignore.
	ActorTypeToOverlap is a superset of the set ActorTypesToIgnore.
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSet<TSoftClassPtr<AActor>> ActorTypesToIgnore{
		TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Script/Landscape.Landscape"))),
		TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Script/Landscape.LandscapeStreamingProxy"))),
	};
};

/*
Filter out components that belong to the ComponentTypeToOverlap subclass,
And it does not appear in ComponentTypesToIgnore (exact match).
ComponentTypeToOverlap is a superset of ComponentTypesToIgnore.
The filtering process in the Actor layer is similar.
Its priority is higher than the ActorsToIgnore of PhotoCatcher instance.
*/
UCLASS(BlueprintType, Blueprintable, ClassGroup = (ViewFinder))
class VFPHOTOCATCHER_API UVFCompsFilterWithClass : public UObject, public IVFCompsFilterInterface
{
	GENERATED_BODY()

public:
	virtual bool Reinitialize_Implementation() override;

	virtual TArray<UPrimitiveComponent *> FilterComps_Implementation(
		const TArray<UPrimitiveComponent *> &Comps) override;

public:
	UPROPERTY(VisibleAnywhere, Transient)
	UClass *CompClassToOverlap = nullptr;

	UPROPERTY(VisibleAnywhere, Transient)
	UClass *ActorClassToOverlap = nullptr;

	UPROPERTY(VisibleAnywhere, Transient)
	TSet<UClass *> CompClassToIgnore;

	UPROPERTY(VisibleAnywhere, Transient)
	TSet<UClass *> ActorClassToIgnore;

	UPROPERTY(VisibleAnywhere, Transient)
	bool bInitialized = false;
};