# Request coal from a TesmioLoader plugin

Your plugin can request coal for all road construction offices. If a construction
stage requires coal, an office can send a dump truck to an aggregate storage.
The building sets the quantity of coal for that stage.

## Get the service and request coal

Save the example as `CoalRequest.cpp` or use the same calls in your existing plugin.
Save the host pointer in `TsmPluginInit`. Get the service in `TsmPluginStart`,
after all plugins have finished initialization. Use the service name and version
from [construction_resources_api.h](../../include/construction_resources_api.h).

```cpp
#include "tesmio_api.h"
#include "construction_resources_api.h"
#include <cstddef>

static const TsmHost* host = nullptr;

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion()
{
    return TSM_API_VERSION;
}

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* tsm, TsmPluginInfo* info)
{
    const auto needed = offsetof(TsmHost, consume) + sizeof(TsmHost::consume);
    if (!tsm || !info || tsm->apiVersion != TSM_API_VERSION ||
        tsm->structSize < needed || !tsm->consume || !tsm->log) {
        return 1;
    }
    host = tsm;
    info->name = "my-mod";
    info->version = "1.0";
    return 0;
}

extern "C" __declspec(dllexport) int TsmPluginStart()
{
    const auto* api = static_cast<const ConstructionResourcesApi*>(
        host->consume(CONSTRUCTION_RESOURCES_SERVICE, CONSTRUCTION_RESOURCES_API_VERSION));
    if (!api || api->structSize < sizeof(*api) || !api->enable) {
        host->log("my-mod  Construction Resources service unavailable");
        return 1;
    }
    if (!api->enable("coal", "my-mod")) {
        host->log("my-mod  Coal request refused");
        return 1;
    }
    host->log("my-mod  Coal request recorded");
    return 0;
}
```

Replace `my-mod` with your plugin name. This example requires the service.
If the service is missing or refuses the request, `TsmPluginStart` returns `1`
to report a startup failure.

## Interpret the result

| Call | When | Meaning of a return value of `1` |
|---|---|---|
| `api->enable("coal", "my-mod")` | In `TsmPluginStart` | The service recorded the request. |
| `api->isEnabled("coal")` | Before the first building definition loads | The plugin has received a request or detected a coal cost so far. |
| `api->isEnabled("coal")` | After the first building definition loads | Construction Resources handles coal. |

The plugin checks the resource name and truck type when the game loads the first
building definition. It then refuses new requests. If startup fails, the service
can stay available, but `isEnabled` returns `0` for all resources.

## Build and use the DLL

1. Open an x64 Developer PowerShell for Visual Studio 2022 in the folder that
   contains `CoalRequest.cpp`. Set the two paths to the TesmioLoader API 4 header
   folder and this repository's [include folder](../../include/).

   ```powershell
   $sdk = '..\TesmioLoader\src'
   $headers = '..\wrsr-construction-resources\include'
   cl.exe /LD /MT /std:c++20 /EHsc "/I$sdk" "/I$headers" CoalRequest.cpp
   ```

2. With the game closed, put `CoalRequest.dll` beside `ConstructionResources.dll`
   in `tesmioloader\plugins\`.
3. Keep `Enabled = 1` in `ConstructionResources.ini`. The plugin can request
   coal even if the player keeps `coal = 0`.
4. Start the game with TesmioLoader. Look for `my-mod  Coal request recorded`
   in `tesmioloader.log`. Then check for `coal` in the `enabled resources:` line.
5. To deliver coal, assign a dump truck to a road construction office. In the
   coal row, select an aggregate storage that has coal.

If the service is unavailable, check the plugin installation and `Enabled`.
If the service recorded a request but the resource is missing, look for
`refused:` in the log. See the [request rules](../for-mod-authors.md).

[Back to Construction Resources](../../README.md)
