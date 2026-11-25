// Copyright 2026, StrangeDS. All Rights Reserved.

#include "VFCompsFilterInterface.h"

#include "VFPhotoCatcherDeveloperSettings.h"

bool IVFCompsFilterInterface::Reinitialize_Implementation()
{
	unimplemented();
	return false;
}

TArray<UPrimitiveComponent *> IVFCompsFilterInterface::FilterComps_Implementation(
	const TArray<UPrimitiveComponent *> &Comps)
{
	unimplemented();
	return Comps;
}

bool UVFCompsFilterWithClass::Reinitialize_Implementation()
{
	bInitialized = false;

	auto Settings = GetDefault<UVFPhotoCatcherDeveloperSettings>();
	CompClassToOverlap = Settings->FilterConfig.ComponentTypeToOverlap.Get();
	ActorClassToOverlap = Settings->FilterConfig.ActorTypeToOverlap.Get();
	if (!ensure(CompClassToOverlap && ActorClassToOverlap))
		return false;

	CompClassToIgnore.Reset();
	for (auto CompType : Settings->FilterConfig.ComponentTypesToIgnore)
	{
		UClass *Type = CompType.Get();
		if (ensure(Type))
			CompClassToIgnore.Add(Type);
	}

	ActorClassToIgnore.Reset();
	for (auto ActorType : Settings->FilterConfig.ActorTypesToIgnore)
	{
		UClass *Type = ActorType.Get();
		if (ensure(Type))
			ActorClassToIgnore.Add(Type);
	}

	bInitialized = true;
	return bInitialized;
}

TArray<UPrimitiveComponent *> UVFCompsFilterWithClass::FilterComps_Implementation(
	const TArray<UPrimitiveComponent *> &Comps)
{
	if (!bInitialized)
		IVFCompsFilterInterface::Execute_Reinitialize(this);

	TArray<UPrimitiveComponent *> Res;
	for (auto Comp : Comps)
	{
		if (!Comp->GetClass()->IsChildOf(CompClassToOverlap))
			continue;
		if (CompClassToIgnore.Contains(Comp->GetClass()))
			continue;

		AActor *Actor = Comp->GetOwner();
		if (!ensure(IsValid(Actor)))
			continue;
		if (!Actor->GetClass()->IsChildOf(ActorClassToOverlap))
			continue;
		if (ActorClassToIgnore.Contains(Actor->GetClass()))
			continue;

		Res.Add(Comp);
	}

	return Res;
}
