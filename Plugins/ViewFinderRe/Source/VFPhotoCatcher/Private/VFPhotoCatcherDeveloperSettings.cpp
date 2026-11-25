// Copyright 2026, StrangeDS. All Rights Reserved.

#include "VFPhotoCatcherDeveloperSettings.h"

#if WITH_EDITOR
#include "VFCompsFilterInterface.h"
#endif

#if WITH_EDITOR
void UVFPhotoCatcherDeveloperSettings::PostEditChangeProperty(
	struct FPropertyChangedEvent &PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	bool NeedSave = false;

	if (!IsValid(FilterConfig.ComponentTypeToOverlap.Get()))
	{
		FilterConfig.ComponentTypeToOverlap = UPrimitiveComponent::StaticClass();
		NeedSave = true;
	}

	if (!IsValid(FilterConfig.ActorTypeToOverlap.Get()))
	{
		FilterConfig.ActorTypeToOverlap = AActor::StaticClass();
		NeedSave = true;
	}

	if (!IsValid(FilterClass) ||
		!FilterClass->ImplementsInterface(UVFCompsFilterInterface::StaticClass()))
	{
		FilterClass = UVFCompsFilterWithClass::StaticClass();
		NeedSave = true;
	}

	// Reset filter after every change.
	Filter = nullptr;

	if (NeedSave)
	{
		Modify();
		SaveConfig();
	}
}
#endif