#include "Modules/ModuleManager.h"

#if HYDROLAB_WITH_MAP
namespace HydroMap { void Register(); void Unregister(); }
#endif

class FDreamHydroLabModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if HYDROLAB_WITH_MAP
        HydroMap::Register();
#endif
    }
    virtual void ShutdownModule() override
    {
#if HYDROLAB_WITH_MAP
        HydroMap::Unregister();
#endif
    }
};

IMPLEMENT_MODULE(FDreamHydroLabModule, DreamHydroLab)
