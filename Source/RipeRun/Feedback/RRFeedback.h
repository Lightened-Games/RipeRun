// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "RRFeedback.generated.h"

class USoundBase;
class UNiagaraSystem;
class UAudioComponent;
class UStaticMesh;
class UMaterialInterface;

/** Name-based lookups of feedback and art assets under the config roots (S_RR_*, NS_RR_*, SM_RR_*, MI_RR_*). */
namespace RRFeedback
{
	RIPERUN_API USoundBase* FindSound(const UObject* Ctx, FName Cue);
	RIPERUN_API UNiagaraSystem* FindVfx(const UObject* Ctx, FName Name);
	RIPERUN_API UStaticMesh* FindMesh(const UObject* Ctx, FName Name);
	RIPERUN_API UMaterialInterface* FindMaterial(const UObject* Ctx, FName Name);
	RIPERUN_API void Sound(const UObject* Ctx, FName Cue, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f);
	RIPERUN_API void Sound2D(const UObject* Ctx, FName Cue, float Volume = 1.0f, float Pitch = 1.0f);
	RIPERUN_API void Vfx(const UObject* Ctx, FName Name, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.0f);
	RIPERUN_API UAudioComponent* Loop2D(const UObject* Ctx, FName Cue, float Volume = 1.0f);
}

/** Heavy shake: a sea fall, a gull strike, a barricade smash. */
UCLASS()
class RIPERUN_API URRImpactShake : public UCameraShakeBase
{
	GENERATED_BODY()
public:
	URRImpactShake(const FObjectInitializer& ObjectInitializer);
};

/** Micro shake: landings, picks, eats. */
UCLASS()
class RIPERUN_API URRMicroShake : public UCameraShakeBase
{
	GENERATED_BODY()
public:
	URRMicroShake(const FObjectInitializer& ObjectInitializer);
};
