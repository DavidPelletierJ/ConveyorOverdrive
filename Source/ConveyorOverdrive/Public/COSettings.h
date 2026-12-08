#pragma once

#include "CoreMinimal.h"

class UObject;
class UWorld;
class USMLSessionSetting;

/** One belt and lift tier's slider range, in items per minute. */
struct FCOTierRange
{
	/** The game's own speed. */
	int32 Vanilla;
	int32 Min;
	int32 Max;
};

/** The sliders' values. They are SML session settings: stored in the save, and the host's count for everyone. */
struct FCOSettings
{
	static constexpr int32 NumTiers = 6;
	static constexpr int32 MinCost = 1;
	static constexpr int32 MaxCost = 10;

	/** Mk.1 to Mk.6. */
	static const FCOTierRange Ranges[NumTiers];

	/** Items per minute. */
	int32 Speed[NumTiers];
	/** Times the normal build cost. */
	int32 Cost[NumTiers];

	/** Every speed at the bottom of its slider, every cost normal. */
	FCOSettings();

	bool operator==(const FCOSettings& Other) const;

	static FCOSettings Read(const UWorld* World);
	static TArray<USMLSessionSetting*> CreateSliders(UObject* Outer);
	/** Whether a session setting is one of ours. */
	static bool IsOurs(const FString& SettingId);
};
