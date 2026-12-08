#pragma once

#include "CoreMinimal.h"
#include "Misc/Variant.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Settings/FGUserSettingCategory.h"
#include "COModules.generated.h"

/** The mod's page in the session settings. */
UCLASS()
class CONVEYOROVERDRIVE_API UCOSettingsCategory : public UFGUserSettingCategory
{
	GENERATED_BODY()
public:
	UCOSettingsCategory();
};

UCLASS()
class CONVEYOROVERDRIVE_API UCOSpeedCategory : public UFGUserSettingCategory
{
	GENERATED_BODY()
public:
	UCOSpeedCategory();
};

UCLASS()
class CONVEYOROVERDRIVE_API UCOCostCategory : public UFGUserSettingCategory
{
	GENERATED_BODY()
public:
	UCOCostCategory();
};

/** Root game instance module: registers the sliders. Found by SML automatically because bRootModule is set. */
UCLASS()
class CONVEYOROVERDRIVE_API UCOGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UCOGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

/** Root game world module: applies the sliders when a save loads and whenever they change. */
UCLASS()
class CONVEYOROVERDRIVE_API UCOGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	UCOGameWorldModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	void OnSettingChanged(FString SettingId, FVariant Value);
	void ApplySettings();

	bool bApplyQueued = false;
};
