#include "COStepper.h"
#include "ConveyorOverdriveModule.h"
#include "Async/ParallelFor.h"
#include "Buildables/FGBuildableConveyorAttachment.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGBuildableSubsystem.h"
#include "FGConveyorChainActor.h"
#include "FGFactoryConnectionComponent.h"
#include "Patching/NativeHookManager.h"
#include <atomic>

namespace
{
	/** The furthest an item may move per step, in cm. A Mk.6 moves this far at 30 fps without any mods. */
	constexpr float MaxStepDistance = 80.f;
	/** Far more than 10,000 items/min needs: the game never ticks more than 66 ms at once, which is 17 steps. */
	constexpr int32 MaxSteps = 64;
	/** With fewer belts than this, handing the work to other threads takes longer than doing it. */
	constexpr int32 MinChainsForThreads = 48;
	constexpr double SecondsBetweenReports = 30.0;

	/** For how many frames nothing on a belt has to move before it counts as idle. */
	constexpr int32 FramesUntilIdle = 10;
	/** Belts that didn't tick for this many frames are gone, or slow enough for the game now. */
	constexpr uint64 FramesUntilForgotten = 10000;

	struct FChainState
	{
		FCOStepper::FSnapshot Last;
		/** Frames since something on the belt moved. */
		int32 StillFrames = 0;
		uint64 LastFrame = 0;
		/** What the belt has to catch up on this frame, left out of the game's tick. 0 if it isn't waiting. */
		float WaitingTime = 0.f;
		float WaitingDistance = 0.f;

		void Update(const FCOStepper::FSnapshot& Now)
		{
			StillFrames = Now == Last ? FMath::Min(StillFrames + 1, FramesUntilIdle) : 0;
			Last = Now;
		}
	};

	/**
	 * Every belt that is too fast for the game's tick. Belts are only added and removed between the game's ticks, so its
	 * threads can each change the state of the belt they are ticking. The belts may be gone: only use one that is waiting.
	 */
	TMap<AFGConveyorChainActor*, FChainState> ChainStates;
	/** Belts that don't have a state yet. */
	TMap<AFGConveyorChainActor*, FChainState> NewChains;
	FCriticalSection NewChainsLock;
	std::atomic<int32> NumIdle = 0;
	/** Set while we run those belts ourselves. The game's own factory tick is never busy at that time. */
	bool bStepping = false;

	struct FSteppedChain
	{
		AFGConveyorChainActor* Chain = nullptr;
		FChainState* State = nullptr;
		float StepTime = 0.f;
		int32 Steps = 0;
		/** Chains in the same group must not run at the same time. Index of another chain in it, or of itself. */
		int32 Group = 0;
	};

	struct FSteppedBuilding
	{
		AFGBuildable* Building = nullptr;
		/** Null for splitters and mergers. */
		AFGBuildableFactory* Factory = nullptr;
		/** The shortest step of its belts. */
		float StepTime = 0.f;
		TArray<int32, TInlineAllocator<4>> Chains;
	};

	float GetTopSpeed(AFGConveyorChainActor* Chain)
	{
		float Speed = 0.f;
		for (const FConveyorChainSplineSegment& Segment : Chain->GetChainSegments())
		{
			Speed = FMath::Max(Speed, Segment.Speed);
		}
		return Speed;
	}

	int32 CountSteps(float Distance)
	{
		return FMath::Clamp(FMath::CeilToInt32(Distance / MaxStepDistance), 1, MaxSteps);
	}

	/**
	 * Spreads a belt's steps over the frame's rounds, which are as many as the fastest belt needs. Always includes the
	 * first and the last round, as the chain does its once-per-frame work there. Needs at least 2 steps.
	 */
	bool IsStepDue(int32 Round, int32 Steps, int32 Rounds)
	{
		if (Steps >= Rounds)
		{
			return true;
		}
		const int32 Step = FMath::DivideAndRoundUp(Round * (Steps - 1), Rounds - 1);
		return Step * (Rounds - 1) / (Steps - 1) == Round;
	}

	int32 FindGroup(TArray<FSteppedChain>& Chains, int32 Index)
	{
		while (Chains[Index].Group != Index)
		{
			Chains[Index].Group = Chains[Chains[Index].Group].Group;
			Index = Chains[Index].Group;
		}
		return Index;
	}

	void JoinGroups(TArray<FSteppedChain>& Chains, int32 A, int32 B)
	{
		const int32 GroupA = FindGroup(Chains, A);
		const int32 GroupB = FindGroup(Chains, B);
		Chains[GroupA].Group = GroupB;
	}

	/** What a belt's end is connected to. */
	AFGBuildable* GetNeighbor(const UFGFactoryConnectionComponent* End)
	{
		const UFGFactoryConnectionComponent* Other = End ? End->GetConnection() : nullptr;
		AFGBuildable* Building = Other ? Other->GetOuterBuildable() : nullptr;
		return IsValid(Building) ? Building : nullptr;
	}

	/** Logs now and then what the fast belts cost. */
	void Report(int32 NumChains, int32 NumBuildings, int32 Rounds, double SetupSeconds, double Seconds)
	{
		static int64 TotalChains = 0;
		static int64 TotalIdle = 0;
		static double TotalSetupSeconds = 0.0;
		TotalChains += NumChains;
		TotalIdle += NumIdle.exchange(0, std::memory_order_relaxed);
		TotalSetupSeconds += SetupSeconds;
		static double LastReport = 0.0;
		static double TotalSeconds = 0.0;
		static double MaxSeconds = 0.0;
		static int64 TotalRounds = 0;
		static int32 Frames = 0;
		TotalSeconds += Seconds;
		MaxSeconds = FMath::Max(MaxSeconds, Seconds);
		TotalRounds += Rounds;
		++Frames;
		const double Now = FPlatformTime::Seconds();
		if (Now - LastReport < SecondsBetweenReports)
		{
			return;
		}
		UE_LOG(LogConveyorOverdrive, Log, TEXT("Fast belts: %.0f moving chains, %.0f idle, %d buildings, %.1f steps per frame, %.2f ms per frame (%.2f ms to set up, most: %.2f ms, over %d frames)"),
			double(TotalChains) / Frames, double(TotalIdle) / Frames, NumBuildings, double(TotalRounds) / Frames,
			TotalSeconds * 1000.0 / Frames, TotalSetupSeconds * 1000.0 / Frames, MaxSeconds * 1000.0, Frames);
		LastReport = Now;
		TotalChains = 0;
		TotalIdle = 0;
		TotalSetupSeconds = 0.0;
		TotalSeconds = 0.0;
		MaxSeconds = 0.0;
		TotalRounds = 0;
		Frames = 0;
	}
}

bool FCOStepper::FSnapshot::operator==(const FSnapshot& Other) const
{
	return LeadIndex == Other.LeadIndex && TailIndex == Other.TailIndex
		&& FMath::IsNearlyEqual(LeadOffset, Other.LeadOffset, 0.1f) && FMath::IsNearlyEqual(TailOffset, Other.TailOffset, 0.1f);
}

FCOStepper::FSnapshot FCOStepper::TakeSnapshot(const AFGConveyorChainActor* Chain)
{
	FSnapshot Snapshot;
	Snapshot.LeadIndex = Chain->mLeadItemIndex;
	Snapshot.TailIndex = Chain->mTailItemIndex;
	// An empty belt has no first or last item.
	const TArray<FConveyorBeltItem>& Items = Chain->mConveyorChainItems;
	if (Items.IsValidIndex(Snapshot.LeadIndex) && Items.IsValidIndex(Snapshot.TailIndex))
	{
		Snapshot.LeadOffset = Items[Snapshot.LeadIndex].Offset;
		Snapshot.TailOffset = Items[Snapshot.TailIndex].Offset;
	}
	return Snapshot;
}

void FCOStepper::InstallHooks()
{
	// Called from several threads at once.
	SUBSCRIBE_METHOD(AFGConveyorChainActor::Factory_Tick, [](auto& Scope, AFGConveyorChainActor* Chain, float DeltaTime)
	{
		if (bStepping)
		{
			return;
		}
		const float Distance = GetTopSpeed(Chain) * DeltaTime;
		const int32 Steps = CountSteps(Distance);
		if (Steps == 1)
		{
			return;
		}
		if (Chain->HasAuthority())
		{
			FChainState* State = ChainStates.Find(Chain);
			if (!State)
			{
				Scope.Cancel();
				FScopeLock Lock(&NewChainsLock);
				FChainState& NewState = NewChains.FindOrAdd(Chain);
				NewState.LastFrame = GFrameCounter;
				NewState.WaitingTime += DeltaTime;
				NewState.WaitingDistance += Distance;
				return;
			}
			State->LastFrame = GFrameCounter;
			if (State->WaitingTime == 0.f && State->StillFrames >= FramesUntilIdle && TakeSnapshot(Chain) == State->Last)
			{
				// One small step, which also takes in the next item if there is room for one.
				Scope(Chain, DeltaTime / Steps);
				State->Update(TakeSnapshot(Chain));
				NumIdle.fetch_add(1, std::memory_order_relaxed);
				return;
			}
			Scope.Cancel();
			State->WaitingTime += DeltaTime;
			State->WaitingDistance += Distance;
			return;
		}
		// Multiplayer clients only move the items they see, and hear from the host what goes on and off the belt.
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			Scope(Chain, DeltaTime / Steps);
		}
	});

	// The game's threads are done with the factory when this returns.
	SUBSCRIBE_METHOD_AFTER(AFGBuildableSubsystem::TickFactory, [](AFGBuildableSubsystem* Subsystem, float DeltaTime, ELevelTick TickType)
	{
		StepWaitingChains();
	});
}

void FCOStepper::StepWaitingChains()
{
	const double StartTime = FPlatformTime::Seconds();
	ChainStates.Append(NewChains);
	NewChains.Reset();

	TArray<FSteppedChain> Chains;
	TMap<AFGConveyorChainActor*, int32> ChainIndices;
	int32 Rounds = 0;
	for (auto It = ChainStates.CreateIterator(); It; ++It)
	{
		FChainState& State = It->Value;
		if (State.WaitingTime == 0.f)
		{
			if (GFrameCounter - State.LastFrame > FramesUntilForgotten)
			{
				It.RemoveCurrent();
			}
			continue;
		}
		if (IsValid(It->Key))
		{
			const int32 Index = Chains.AddDefaulted();
			FSteppedChain& Chain = Chains[Index];
			Chain.Chain = It->Key;
			Chain.State = &State;
			Chain.Steps = FMath::Max(2, CountSteps(State.WaitingDistance));
			Chain.StepTime = State.WaitingTime / Chain.Steps;
			Chain.Group = Index;
			ChainIndices.Add(It->Key, Index);
			Rounds = FMath::Max(Rounds, Chain.Steps);
		}
		State.WaitingTime = 0.f;
		State.WaitingDistance = 0.f;
	}
	if (Chains.IsEmpty())
	{
		NumIdle = 0;
		return;
	}

	TArray<FSteppedBuilding> Buildings;
	TMap<AFGBuildable*, int32> BuildingIndices;
	auto AddBuilding = [&](AFGBuildable* Building, int32 ChainIndex)
	{
		const float StepTime = Chains[ChainIndex].StepTime;
		int32& Index = BuildingIndices.FindOrAdd(Building, INDEX_NONE);
		if (Index == INDEX_NONE)
		{
			Index = Buildings.AddDefaulted();
			Buildings[Index].Building = Building;
			Buildings[Index].Factory = Cast<AFGBuildableFactory>(Building);
			Buildings[Index].StepTime = StepTime;
		}
		Buildings[Index].StepTime = FMath::Min(Buildings[Index].StepTime, StepTime);
		Buildings[Index].Chains.AddUnique(ChainIndex);
	};

	TMap<AFGBuildable*, int32> FirstChainFrom;
	for (int32 Index = 0; Index < Chains.Num(); ++Index)
	{
		const AFGConveyorChainActor* Chain = Chains[Index].Chain;
		AFGBuildable* Source = GetNeighbor(Chain->mConnection0);
		if (const AFGBuildableConveyorBase* Conveyor = Cast<AFGBuildableConveyorBase>(Source))
		{
			// Takes items straight from another chain.
			if (const int32* Other = ChainIndices.Find(Conveyor->GetConveyorChainActor()))
			{
				JoinGroups(Chains, Index, *Other);
			}
		}
		else if (Source)
		{
			// Belts that take from the same building must take turns.
			JoinGroups(Chains, Index, FirstChainFrom.FindOrAdd(Source, Index));
			// Splitters and mergers pass items on in their tick, so they have to keep up with their fastest belt.
			if (Source->IsA<AFGBuildableConveyorAttachment>())
			{
				AddBuilding(Source, Index);
			}
		}
		AFGBuildable* Target = GetNeighbor(Chain->mConnection1);
		if (Target && !Target->IsA<AFGBuildableConveyorBase>() && (Target->IsA<AFGBuildableConveyorAttachment>() || Target->IsA<AFGBuildableFactory>()))
		{
			AddBuilding(Target, Index);
		}
	}

	// The chains ordered by group, and where each group starts.
	TArray<int32> Order;
	Order.Reserve(Chains.Num());
	for (int32 Index = 0; Index < Chains.Num(); ++Index)
	{
		Chains[Index].Group = FindGroup(Chains, Index);
		Order.Add(Index);
	}
	Order.Sort([&Chains](int32 A, int32 B)
	{
		return Chains[A].Group != Chains[B].Group ? Chains[A].Group < Chains[B].Group : A < B;
	});
	TArray<int32> GroupStarts;
	for (int32 Position = 0; Position < Order.Num(); ++Position)
	{
		if (Position == 0 || Chains[Order[Position]].Group != Chains[Order[Position - 1]].Group)
		{
			GroupStarts.Add(Position);
		}
	}
	const int32 NumGroups = GroupStarts.Num();
	GroupStarts.Add(Order.Num());

	const uint8 SubStepBefore = AFGBuildableSubsystem::mCurrentSubStep;
	const uint8 SubStepMaxBefore = AFGBuildableSubsystem::mCurrentSubStepMax;
	const EParallelForFlags Flags = Chains.Num() < MinChainsForThreads ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None;
	const double SetupSeconds = FPlatformTime::Seconds() - StartTime;
	bStepping = true;
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		AFGBuildableSubsystem::mCurrentSubStep = static_cast<uint8>(Round);
		AFGBuildableSubsystem::mCurrentSubStepMax = static_cast<uint8>(Rounds - 1);

		// First all belts, then all buildings, like the game does. A belt takes items from the building before it and
		// moves them along. A building takes items from its belts.
		ParallelFor(TEXT("ConveyorOverdrive.Chains"), NumGroups, 8, [&](int32 Group)
		{
			for (int32 Position = GroupStarts[Group]; Position < GroupStarts[Group + 1]; ++Position)
			{
				const FSteppedChain& Chain = Chains[Order[Position]];
				if (IsStepDue(Round, Chain.Steps, Rounds))
				{
					Chain.Chain->Factory_Tick(Chain.StepTime);
				}
			}
		}, Flags);
		ParallelFor(TEXT("ConveyorOverdrive.Buildings"), Buildings.Num(), 8, [&](int32 Index)
		{
			const FSteppedBuilding& Building = Buildings[Index];
			if (!Building.Chains.ContainsByPredicate([&](int32 Chain) { return IsStepDue(Round, Chains[Chain].Steps, Rounds); }))
			{
				return;
			}
			if (Building.Factory)
			{
				// Only takes items in. Its production already had this frame's time.
				Building.Factory->Factory_CollectInput();
			}
			else
			{
				Building.Building->Factory_Tick(Building.StepTime);
			}
		}, Flags);
	}
	bStepping = false;
	AFGBuildableSubsystem::mCurrentSubStep = SubStepBefore;
	AFGBuildableSubsystem::mCurrentSubStepMax = SubStepMaxBefore;

	for (const FSteppedChain& Chain : Chains)
	{
		Chain.State->Update(TakeSnapshot(Chain.Chain));
	}

	Report(Chains.Num(), Buildings.Num(), Rounds, SetupSeconds, FPlatformTime::Seconds() - StartTime);
}
