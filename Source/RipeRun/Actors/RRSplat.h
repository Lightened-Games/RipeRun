// Copyright Ripe Run. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/RRTypes.h"
#include "RRSplat.generated.h"

class UStaticMeshComponent;
class ARRGull;

/** Dumped fruit splattered on the sand. It stays for the round and draws gulls that dive at anything nearby. */
UCLASS()
class RIPERUN_API ARRSplat : public AActor
{
	GENERATED_BODY()

public:
	ARRSplat();

	UPROPERTY(VisibleAnywhere, Category = "RipeRun") TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") TSubclassOf<ARRGull> GullClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") int32 GullsPerSplat = 2;
	/** Gulls fly in from this far away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float GullArriveDistance = 2600.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tuning") float SplatScale = 1.0f;

	void Init(ERRFruitType InType);
};
