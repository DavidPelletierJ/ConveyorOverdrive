#include "COTiers.h"
#include "COSettings.h"
#include "ConveyorOverdriveModule.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "EngineUtils.h"
#include "FGConveyorChainActor.h"
#include "FGRecipe.h"

namespace
{
	/** A belt or lift of one tier, with what it was like before we changed it. */
	struct FConveyorType
	{
		int32 Tier = 0;
		AFGBuildableConveyorBase* Defaults = nullptr;
		FText Description;
		UFGRecipe* Recipe = nullptr;
		TArray<FItemAmount> Ingredients;
	};

	template <typename T>
	T* LoadDefaults(const FString& Path)
	{
		UClass* Class = LoadClass<T>(nullptr, *Path);
		if (!Class)
		{
			UE_LOG(LogConveyorOverdrive, Error, TEXT("Could not load %s"), *Path);
			return nullptr;
		}
		// Unloaded between saves, it would come back without our changes.
		Class->AddToRoot();
		return Class->GetDefaultObject<T>();
	}

	const TArray<FConveyorType>& GetTypes()
	{
		static TArray<FConveyorType> Types;
		if (Types.IsEmpty())
		{
			for (int32 Tier = 0; Tier < FCOSettings::NumTiers; ++Tier)
			{
				for (const TCHAR* Kind : { TEXT("ConveyorBelt"), TEXT("ConveyorLift") })
				{
					const FString Name = FString::Printf(TEXT("%sMk%d"), Kind, Tier + 1);
					FConveyorType& Type = Types.AddDefaulted_GetRef();
					Type.Tier = Tier;
					Type.Defaults = LoadDefaults<AFGBuildableConveyorBase>(
						FString::Printf(TEXT("/Game/FactoryGame/Buildable/Factory/%s/Build_%s.Build_%s_C"), *Name, *Name, *Name));
					Type.Recipe = LoadDefaults<UFGRecipe>(
						FString::Printf(TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_%s.Recipe_%s_C"), *Name, *Name));
					if (Type.Defaults)
					{
						Type.Description = Type.Defaults->mDescription;
					}
					if (Type.Recipe)
					{
						Type.Ingredients = Type.Recipe->GetIngredients();
					}
				}
			}
		}
		return Types;
	}

	/** "Transports up to 60 resources per minute" with the new number, in whatever language the game is in. */
	FText WithSpeed(const FText& Description, int32 Vanilla, int32 Speed)
	{
		const FString Text = Description.ToString();
		// Mk.6 can be written as 1200 or 1,200.
		for (const FString& Old : { FString::FromInt(Vanilla), FText::AsNumber(Vanilla).ToString() })
		{
			int32 At = Text.Find(Old, ESearchCase::CaseSensitive);
			while (At != INDEX_NONE)
			{
				const int32 End = At + Old.Len();
				if ((At == 0 || !FChar::IsDigit(Text[At - 1])) && (End == Text.Len() || !FChar::IsDigit(Text[End])))
				{
					return FText::FromString(Text.Left(At) + FText::AsNumber(Speed).ToString() + Text.Mid(End));
				}
				At = Text.Find(Old, ESearchCase::CaseSensitive, ESearchDir::FromStart, End);
			}
		}
		return Description;
	}
}

void FCOTiers::Apply(UWorld* World, const FCOSettings& Settings)
{
	static TOptional<FCOSettings> Applied;
	if (!Applied.IsSet() || !(Applied.GetValue() == Settings))
	{
		Applied = Settings;
		ApplyToClasses(Settings);
	}
	ApplyToWorld(World);
}

void FCOTiers::ApplyToClasses(const FCOSettings& Settings)
{
	for (const FConveyorType& Type : GetTypes())
	{
		const int32 PerMinute = Settings.Speed[Type.Tier];
		if (Type.Defaults)
		{
			// Items sit 120 cm apart, so this many cm per second brings that many past a point per minute.
			Type.Defaults->mSpeed = PerMinute * AFGBuildableConveyorBase::ITEM_SPACING / 60.f;
			Type.Defaults->mDescription = WithSpeed(Type.Description, FCOSettings::Ranges[Type.Tier].Vanilla, PerMinute);
		}
		if (Type.Recipe)
		{
			Type.Recipe->mIngredients = Type.Ingredients;
			for (FItemAmount& Item : Type.Recipe->mIngredients)
			{
				Item.Amount *= Settings.Cost[Type.Tier];
			}
		}
	}
	for (int32 Tier = 0; Tier < FCOSettings::NumTiers; ++Tier)
	{
		UE_LOG(LogConveyorOverdrive, Log, TEXT("Mk.%d: %d items/min, %dx cost"), Tier + 1, Settings.Speed[Tier], Settings.Cost[Tier]);
	}
}

void FCOTiers::ApplyToWorld(UWorld* World)
{
	TMap<const UClass*, float> Speeds;
	for (const FConveyorType& Type : GetTypes())
	{
		if (Type.Defaults)
		{
			Speeds.Add(Type.Defaults->GetClass(), Type.Defaults->mSpeed);
		}
	}

	int32 NumChanged = 0;
	for (TActorIterator<AFGBuildableConveyorBase> It(World); It; ++It)
	{
		const float* Speed = Speeds.Find(It->GetClass());
		if (Speed && It->mSpeed != *Speed)
		{
			It->mSpeed = *Speed;
			++NumChanged;
		}
	}
	if (NumChanged == 0)
	{
		return;
	}

	// Connected belts and lifts move their items as one chain, which keeps its own copy of their speeds.
	for (TActorIterator<AFGConveyorChainActor> It(World); It; ++It)
	{
		bool bVariable = false;
		float First = -1.f;
		for (const FConveyorChainSplineSegment& Segment : It->GetChainSegments())
		{
			if (const AFGBuildableConveyorBase* Conveyor = Segment.ConveyorBase)
			{
				const_cast<FConveyorChainSplineSegment&>(Segment).SetSpeed(Conveyor->GetSpeed());
			}
			First = First < 0.f ? Segment.Speed : First;
			bVariable |= Segment.Speed != First;
		}
		It->mHasVariableSpeedBelts = bVariable;
	}
	UE_LOG(LogConveyorOverdrive, Log, TEXT("Changed the speed of %d belts and lifts"), NumChanged);
}
