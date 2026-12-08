#include "COModules.h"
#include "COSettings.h"
#include "COTiers.h"
#include "ConveyorOverdriveModule.h"
#include "Engine/World.h"
#include "Interfaces/IPluginManager.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "ConveyorOverdrive"

UCOSettingsCategory::UCOSettingsCategory()
{
	mDisplayName = LOCTEXT("Category", "Conveyor Overdrive");
}

UCOSpeedCategory::UCOSpeedCategory()
{
	mDisplayName = LOCTEXT("SpeedCategory", "Speed");
	mMenuPriority = 0.f;
}

UCOCostCategory::UCOCostCategory()
{
	mDisplayName = LOCTEXT("CostCategory", "Build cost");
	mMenuPriority = 1.f;
}

UCOGameInstanceModule::UCOGameInstanceModule()
{
	bRootModule = true;
}

void UCOGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// The sliders are registered during INITIALIZATION (in Super), so they must exist by then.
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		for (USMLSessionSetting* Slider : FCOSettings::CreateSliders(this))
		{
			SessionSettings.Add(Slider);
		}
		// These set the same belts' speeds, or step fast belts themselves.
		for (const TCHAR* Other : { TEXT("EnhancedConveyors"), TEXT("SpeedyBelt"), TEXT("Hyperbelt") })
		{
			const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(Other);
			if (Plugin && Plugin->IsEnabled())
			{
				UE_LOG(LogConveyorOverdrive, Warning, TEXT("%s is installed too. Both mods change conveyors: turn one of them off."), *Plugin->GetFriendlyName());
			}
		}
	}
	Super::DispatchLifecycleEvent(Phase);
}

UCOGameWorldModule::UCOGameWorldModule()
{
	bRootModule = true;
}

void UCOGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	Super::DispatchLifecycleEvent(Phase);
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		if (USessionSettingsManager* Manager = GetWorld()->GetSubsystem<USessionSettingsManager>())
		{
			Manager->SubscribeToAllOptionUpdates(FOnOptionUpdated::CreateUObject(this, &UCOGameWorldModule::OnSettingChanged));
		}
		ApplySettings();
	}
	else if (Phase == ELifecyclePhase::POST_INITIALIZATION)
	{
		// Again, for belts the save brought in since.
		ApplySettings();
	}
}

void UCOGameWorldModule::OnSettingChanged(FString SettingId, FVariant Value)
{
	// Joining a game or resetting the page changes all sliders at once: go through the belts only once.
	if (FCOSettings::IsOurs(SettingId) && !bApplyQueued)
	{
		bApplyQueued = true;
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UCOGameWorldModule::ApplySettings);
	}
}

void UCOGameWorldModule::ApplySettings()
{
	bApplyQueued = false;
	FCOTiers::Apply(GetWorld(), FCOSettings::Read(GetWorld()));
}

#undef LOCTEXT_NAMESPACE
