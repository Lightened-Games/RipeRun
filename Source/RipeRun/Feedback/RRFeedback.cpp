// Copyright Ripe Run. All Rights Reserved.

#include "Feedback/RRFeedback.h"
#include "Data/RRMatchConfig.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"
#include "Sound/SoundBase.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "RipeRun.h"

namespace RRFeedback
{
	static TSet<FName> Missing;

	template <typename T>
	static T* Find(const FString& Root, const FString& Prefix, FName Name)
	{
		const FString Asset = Prefix + Name.ToString();
		const FString Path = FString::Printf(TEXT("%s/%s.%s"), *Root, *Asset, *Asset);
		T* Obj = FindObject<T>(nullptr, *Path);
		if (!Obj && !Missing.Contains(FName(*Path)))
		{
			Obj = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Obj)
			{
				Missing.Add(FName(*Path));
				UE_LOG(LogRipeRun, Warning, TEXT("[RipeRun] Missing asset %s"), *Path);
			}
		}
		return Obj;
	}

	USoundBase* FindSound(const UObject* Ctx, FName Cue) { return Find<USoundBase>(URRMatchConfig::Get(Ctx)->SoundRoot, TEXT("S_RR_"), Cue); }
	UNiagaraSystem* FindVfx(const UObject* Ctx, FName Name) { return Find<UNiagaraSystem>(URRMatchConfig::Get(Ctx)->VfxRoot, TEXT("NS_RR_"), Name); }
	UStaticMesh* FindMesh(const UObject* Ctx, FName Name) { return Find<UStaticMesh>(URRMatchConfig::Get(Ctx)->MeshRoot, TEXT("SM_RR_"), Name); }
	UMaterialInterface* FindMaterial(const UObject* Ctx, FName Name) { return Find<UMaterialInterface>(URRMatchConfig::Get(Ctx)->MaterialRoot, TEXT("MI_RR_"), Name); }

	void Sound(const UObject* Ctx, FName Cue, const FVector& Location, float Volume, float Pitch)
	{
		if (USoundBase* S = FindSound(Ctx, Cue))
		{
			UGameplayStatics::PlaySoundAtLocation(Ctx, S, Location, Volume, Pitch);
		}
	}

	void Sound2D(const UObject* Ctx, FName Cue, float Volume, float Pitch)
	{
		if (USoundBase* S = FindSound(Ctx, Cue))
		{
			UGameplayStatics::PlaySound2D(Ctx, S, Volume, Pitch);
		}
	}

	void Vfx(const UObject* Ctx, FName Name, const FVector& Location, const FRotator& Rotation, float Scale)
	{
		if (UNiagaraSystem* N = FindVfx(Ctx, Name))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(Ctx, N, Location, Rotation, FVector(Scale), true, true, ENCPoolMethod::AutoRelease);
		}
	}

	UAudioComponent* Loop2D(const UObject* Ctx, FName Cue, float Volume)
	{
		if (USoundBase* S = FindSound(Ctx, Cue))
		{
			return UGameplayStatics::SpawnSound2D(Ctx, S, Volume, 1.0f, 0.0f, nullptr, false, false);
		}
		return nullptr;
	}
}

namespace RRShake
{
	UPerlinNoiseCameraShakePattern* Make(UCameraShakeBase* Owner, float Duration, float BlendOut, float Loc, float Rot, float Freq)
	{
		UPerlinNoiseCameraShakePattern* P = Owner->CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("Pattern"));
		P->Duration = Duration;
		P->BlendInTime = 0.02f;
		P->BlendOutTime = BlendOut;
		P->LocationAmplitudeMultiplier = 1.0f;
		P->LocationFrequencyMultiplier = 1.0f;
		P->X.Amplitude = Loc * 0.5f; P->X.Frequency = Freq;
		P->Y.Amplitude = Loc;        P->Y.Frequency = Freq * 1.1f;
		P->Z.Amplitude = Loc;        P->Z.Frequency = Freq * 1.3f;
		P->RotationAmplitudeMultiplier = 1.0f;
		P->RotationFrequencyMultiplier = 1.0f;
		P->Pitch.Amplitude = Rot;        P->Pitch.Frequency = Freq * 1.2f;
		P->Yaw.Amplitude = Rot * 0.6f;   P->Yaw.Frequency = Freq;
		P->Roll.Amplitude = Rot * 0.8f;  P->Roll.Frequency = Freq * 0.9f;
		return P;
	}
}

URRImpactShake::URRImpactShake(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bSingleInstance = false;
	SetRootShakePattern(RRShake::Make(this, 0.4f, 0.22f, 9.0f, 1.2f, 20.0f));
}

URRMicroShake::URRMicroShake(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bSingleInstance = false;
	SetRootShakePattern(RRShake::Make(this, 0.16f, 0.1f, 2.5f, 0.3f, 26.0f));
}
