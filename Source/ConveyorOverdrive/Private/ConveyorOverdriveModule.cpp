#include "ConveyorOverdriveModule.h"
#include "COStepper.h"

DEFINE_LOG_CATEGORY(LogConveyorOverdrive);

void FConveyorOverdriveModule::StartupModule()
{
	// SML native hooks only work in the packaged game, not in the editor.
#if !WITH_EDITOR
	FCOStepper::InstallHooks();
#endif
}

IMPLEMENT_MODULE(FConveyorOverdriveModule, ConveyorOverdrive)
