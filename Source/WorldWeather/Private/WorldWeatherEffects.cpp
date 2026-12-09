// Copyright Daniel Raquel. All Rights Reserved.

#include "WorldWeatherEffects.h"
#include "WorldWeather.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "NiagaraSystem.h"

static TAutoConsoleVariable<int32> CVarWorldWeatherEffectsPrepareInEditor(
	TEXT("ww.Effects.PrepareInEditor"), 1,
	TEXT("In an editor's play session, compile the weather's Niagara systems in the viewers' BeginPlay instead of at their ")
	TEXT("first activation (1 on, 0 off: A/B; G279). A cooked game has nothing to compile"),
	ECVF_Default);

bool WorldWeatherEffects::PrepareForPlay(UNiagaraSystem* System, const UObject* WorldContext)
{
#if WITH_EDITORONLY_DATA
	if (!System || CVarWorldWeatherEffectsPrepareInEditor.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld() || !System->NeedsRequestCompile())
	{
		return false;
	}
	// The same call the first activation makes (UNiagaraComponent's readiness check): it runs the deferred request, the
	// system's digest and its rapid iteration parameters, on this thread.
	const double Start = FPlatformTime::Seconds();
	System->PollForCompilationComplete(/*bFlushRequestCompile=*/true);
	UE_LOG(LogWorldWeather, Log, TEXT("WorldWeather: %s compiled for play in %.1f ms (ahead of its first activation, G279)."),
		*System->GetName(), (FPlatformTime::Seconds() - Start) * 1000.0);
	return true;
#else
	return false;
#endif
}
