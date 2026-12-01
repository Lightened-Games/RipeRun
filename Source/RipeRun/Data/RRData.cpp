// Copyright Ripe Run. All Rights Reserved.

#include "Data/RRMatchConfig.h"
#include "Data/RRHUDStyle.h"
#include "Interfaces/RRInterfaces.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameModeBase.h"

const URRMatchConfig* URRMatchConfig::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const IRRMatchInfo* Match = World ? Cast<IRRMatchInfo>(World->GetAuthGameMode()) : nullptr;
	const URRMatchConfig* Config = Match ? Match->RR_Config() : nullptr;
	return Config ? Config : GetDefault<URRMatchConfig>();
}

namespace
{
	FLinearColor Hex(uint8 R, uint8 G, uint8 B, float A = 1.0f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B, 255));
		C.A = A;
		return C;
	}
}

URRHUDStyle::URRHUDStyle()
{
	Text = Hex(0xF4, 0xEF, 0xE6, 1.0f);
	Accent = Hex(0xF2, 0xB3, 0x3D);
	Danger = Hex(0xE0, 0x50, 0x3A);
	Unripe = Hex(0x8D, 0xB3, 0x5A);
	Track = FLinearColor(1.0f, 1.0f, 1.0f, 0.18f);
	Scrim = FLinearColor(0.0f, 0.02f, 0.03f, 0.42f);
	const TCHAR* Names[] = { TEXT("Spring"), TEXT("Wing"), TEXT("Frost"), TEXT("Iron"), TEXT("Golden") };
	const ERRFruitType Types[] = { ERRFruitType::Spring, ERRFruitType::Wing, ERRFruitType::Frost, ERRFruitType::Iron, ERRFruitType::Golden };
	for (int32 I = 0; I < 5; ++I)
	{
		const FString Path = FString::Printf(TEXT("/Game/RipeRun/UI/T_RR_UI_%s.T_RR_UI_%s"), Names[I], Names[I]);
		FruitIcons.Add(Types[I], TSoftObjectPtr<UTexture2D>(FSoftObjectPath(Path)));
	}
}
