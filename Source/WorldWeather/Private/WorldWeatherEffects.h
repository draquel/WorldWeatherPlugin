// Copyright Daniel Raquel. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UNiagaraSystem;
class UObject;

/** The weather's Niagara systems, shared by the precipitation and the lightning components. */
namespace WorldWeatherEffects
{
	/**
	 * In an editor's play session, compiles what a Niagara system still has to compile before its first activation
	 * (`UNiagaraSystem::NeedsRequestCompile`): the first activation does it on the game thread inside its frame (the rain's
	 * 52 ms, the storm's bolt 38 ms, G279), so a viewer does it once in its BeginPlay instead. A cooked game has the
	 * compiled scripts and does nothing here; so does `ww.Effects.PrepareInEditor 0` (A/B).
	 *
	 * @param System The system the component will activate (null does nothing)
	 * @param WorldContext An object of the play world, for the log and the world type
	 * @return True when the system had a compile to run and ran it now
	 */
	bool PrepareForPlay(UNiagaraSystem* System, const UObject* WorldContext);
}
