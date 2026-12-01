// Copyright Ripe Run. All Rights Reserved.

#include "Framework/RREventSubsystem.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

URREventSubsystem* URREventSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<URREventSubsystem>() : nullptr;
}

bool URREventSubsystem::PromptOnce(FName PromptId, const FText& Text, const FVector& WorldLocation, bool bDanger)
{
	if (Prompted.Contains(PromptId))
	{
		return false;
	}
	Prompted.Add(PromptId);
	OnPrompt.Broadcast(PromptId, Text, WorldLocation, bDanger);
	return true;
}
