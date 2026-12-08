#pragma once

#include "CoreMinimal.h"

class AFGConveyorChainActor;

/**
 * Keeps fast belts from losing items.
 *
 * The game moves a belt's items once per factory tick. If an item moves more than one place (120 cm) in a tick, items
 * get lost, and the building at the belt's end only takes one item per tick. So a belt that would move too far is left
 * out of the game's tick, and runs right after it in several small steps. After each step, the buildings at its ends
 * get their turn too. Belts that are slow enough at the current frame rate are left to the game.
 *
 * Belts where nothing moves (empty, or backed up) don't need all those steps: how much time passes makes no difference
 * to them. They take one small step in the game's own tick, until something on them moves again.
 *
 * The idea and the research behind it come from Hyperbelt by Josh Bowden (MIT, see THIRD_PARTY.md).
 */
class FCOStepper
{
public:
	static void InstallHooks();

	/** Where a belt's first and last item are. While these stay the same, nothing on the belt moves. */
	struct FSnapshot
	{
		int32 LeadIndex = INDEX_NONE;
		int32 TailIndex = INDEX_NONE;
		float LeadOffset = 0.f;
		float TailOffset = 0.f;

		bool operator==(const FSnapshot& Other) const;
	};

private:
	static FSnapshot TakeSnapshot(const AFGConveyorChainActor* Chain);
	/** Runs the belts that were left out of the game's tick. */
	static void StepWaitingChains();
};
