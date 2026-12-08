#pragma once

#include "CoreMinimal.h"

class UWorld;
struct FCOSettings;

/** Puts the sliders' values on the game's Mk.1 to Mk.6 belts and lifts. */
class FCOTiers
{
public:
	/** Game thread only. Changes the belt classes and recipes, and every belt and lift that is already in the world. */
	static void Apply(UWorld* World, const FCOSettings& Settings);

private:
	static void ApplyToClasses(const FCOSettings& Settings);
	static void ApplyToWorld(UWorld* World);
};
