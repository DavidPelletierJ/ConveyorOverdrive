#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogConveyorOverdrive, Log, All);

class FConveyorOverdriveModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
};
