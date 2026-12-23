#include "HAL/IConsoleManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

// URendererSettings refers to these two Niagara variables. Niagara is not used (see Docs/TECHNIQUES.md), and the missing
// names would be logged as errors, which makes commandlets and cooks report failure.
static TAutoConsoleVariable<int32> CVarSimX(TEXT("fx.GPUSimulationTextureSizeX"), 1024, TEXT("Unused: Niagara is disabled."));
static TAutoConsoleVariable<int32> CVarSimY(TEXT("fx.GPUSimulationTextureSizeY"), 1024, TEXT("Unused: Niagara is disabled."));

class FMissileCircusRenderModule : public IModuleInterface
{
	virtual void StartupModule() override
	{
		AddShaderSourceDirectoryMapping(TEXT("/MissileCircus"), FPaths::Combine(IPluginManager::Get().FindPlugin(TEXT("MissileCircusRender"))->GetBaseDir(), TEXT("Shaders/Private")));
	}
};
IMPLEMENT_MODULE(FMissileCircusRenderModule, MissileCircusRender);
