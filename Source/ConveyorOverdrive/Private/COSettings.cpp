#include "COSettings.h"
#include "COModules.h"
#include "ConveyorOverdriveModule.h"
#include "Engine/World.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "Settings/FGUserSettingApplyType.h"

#define LOCTEXT_NAMESPACE "ConveyorOverdrive"

const FCOTierRange FCOSettings::Ranges[NumTiers] = {
	{ 60, 100, 1000 },
	{ 120, 500, 2000 },
	{ 270, 1000, 5000 },
	{ 480, 2000, 7500 },
	{ 780, 3000, 10000 },
	{ 1200, 4000, 10000 },
};

namespace
{
	const TCHAR* IdPrefix = TEXT("ConveyorOverdrive.");

	// These names are stored in saves: don't change them.
	FString SpeedId(int32 Tier) { return FString::Printf(TEXT("%sMk%d.Speed"), IdPrefix, Tier + 1); }
	FString CostId(int32 Tier) { return FString::Printf(TEXT("%sMk%d.Cost"), IdPrefix, Tier + 1); }

	int32 ReadNumber(const USessionSettingsManager* Manager, const FString& Id, int32 Default, int32 Min, int32 Max)
	{
		const UFGUserSettingApplyType* Setting = Manager->FindUserSetting(Id);
		const FVariant Value = Setting ? Setting->GetAppliedValue() : FVariant();
		double Number = Default;
		switch (Value.GetType())
		{
		case EVariantTypes::Float: Number = Value.GetValue<float>(); break;
		case EVariantTypes::Double: Number = Value.GetValue<double>(); break;
		case EVariantTypes::Int32: Number = Value.GetValue<int32>(); break;
		default: UE_LOG(LogConveyorOverdrive, Warning, TEXT("No usable value for %s, using %d"), *Id, Default); break;
		}
		return FMath::Clamp(FMath::RoundToInt32(Number), Min, Max);
	}

	USMLSessionSetting* CreateSlider(UObject* Outer, const FString& Id, const FText& Name, const FText& Tooltip,
		TSubclassOf<UFGUserSettingCategory> SubCategory, int32 Order, int32 Default, int32 Min, int32 Max)
	{
		USMLSessionSetting* Setting = NewObject<USMLSessionSetting>(Outer, *Id.Replace(TEXT("."), TEXT("_")));
		Setting->StrId = Id;
		Setting->DisplayName = Name;
		Setting->ToolTip = Tooltip;
		Setting->WidgetsToCreate = { FSettingsWidgetLocationDescriptor(UCOSettingsCategory::StaticClass(), SubCategory, nullptr, Order) };
		Setting->ApplyType = UFGUserSettingApplyType::StaticClass();
		UFGUserSetting_Slider* Slider = NewObject<UFGUserSetting_Slider>(Setting);
		Slider->MinValue = Slider->MinDisplayValue = Min;
		Slider->MaxValue = Slider->MaxDisplayValue = Max;
		Slider->MaxFractionalDigits = 0;
		Slider->DefaultSliderValue = Default;
		Setting->ValueSelector = Slider;
		return Setting;
	}
}

FCOSettings::FCOSettings()
{
	for (int32 Tier = 0; Tier < NumTiers; ++Tier)
	{
		Speed[Tier] = Ranges[Tier].Min;
		Cost[Tier] = MinCost;
	}
}

bool FCOSettings::operator==(const FCOSettings& Other) const
{
	for (int32 Tier = 0; Tier < NumTiers; ++Tier)
	{
		if (Speed[Tier] != Other.Speed[Tier] || Cost[Tier] != Other.Cost[Tier])
		{
			return false;
		}
	}
	return true;
}

FCOSettings FCOSettings::Read(const UWorld* World)
{
	FCOSettings Settings;
	if (const USessionSettingsManager* Manager = World ? World->GetSubsystem<USessionSettingsManager>() : nullptr)
	{
		for (int32 Tier = 0; Tier < NumTiers; ++Tier)
		{
			Settings.Speed[Tier] = ReadNumber(Manager, SpeedId(Tier), Settings.Speed[Tier], Ranges[Tier].Min, Ranges[Tier].Max);
			Settings.Cost[Tier] = ReadNumber(Manager, CostId(Tier), Settings.Cost[Tier], MinCost, MaxCost);
		}
	}
	return Settings;
}

TArray<USMLSessionSetting*> FCOSettings::CreateSliders(UObject* Outer)
{
	const FCOSettings Defaults;
	TArray<USMLSessionSetting*> Sliders;
	for (int32 Tier = 0; Tier < NumTiers; ++Tier)
	{
		const FCOTierRange& Range = Ranges[Tier];
		Sliders.Add(CreateSlider(Outer, SpeedId(Tier),
			FText::Format(LOCTEXT("SpeedName", "Mk.{0} belt and lift (items per minute)"), Tier + 1),
			FText::Format(LOCTEXT("SpeedTooltip",
				"How many items Mk.{0} conveyor belts and lifts move per minute, from {1} to {2}. Without this mod it is {3}.\n"
				"Also changes the ones you already built.\n"
				"Very fast belts cost some performance, more so if you have many of them."),
				Tier + 1, Range.Min, Range.Max, Range.Vanilla),
			UCOSpeedCategory::StaticClass(), Tier, Defaults.Speed[Tier], Range.Min, Range.Max));
		Sliders.Add(CreateSlider(Outer, CostId(Tier),
			FText::Format(LOCTEXT("CostName", "Mk.{0} belt and lift (times normal cost)"), Tier + 1),
			FText::Format(LOCTEXT("CostTooltip",
				"How many items it takes to build Mk.{0} conveyor belts and lifts. 1 is the normal cost, 10 is ten times as much."),
				Tier + 1),
			UCOCostCategory::StaticClass(), Tier, Defaults.Cost[Tier], MinCost, MaxCost));
	}
	return Sliders;
}

bool FCOSettings::IsOurs(const FString& SettingId)
{
	return SettingId.StartsWith(IdPrefix);
}

#undef LOCTEXT_NAMESPACE
