#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <cstdio>
#include "scene-log.h"
#include <cstring>
#include <vector>
using Microsoft::WRL::ComPtr;
#ifdef VR_SCENE
int RunScene(XrInstance, XrSystemId, XrSession, ID3D11Device*, ID3D11DeviceContext*);
int TestSceneShaders();
#endif
static XrInstance instance = XR_NULL_HANDLE;
static bool check(XrResult result, const char* operation) {
    char name[XR_MAX_RESULT_STRING_SIZE] = {};
    if (instance) xrResultToString(instance, result, name);
    ScenePrintf("%s: %d %s\n", operation, result, name);
    return XR_SUCCEEDED(result);
}
int main(int argc, char** argv) {
#ifdef VR_SCENE
    if (argc == 2 && !strcmp(argv[1], "--self-test")) return TestSceneShaders();
#else
    (void)argc; (void)argv;
#endif
    (void)SceneLogger(); // Start diagnostic writer before entering the XR frame loop.
    ScenePrintf("Fallout3VR OpenXR diagnostic - %zu-bit\n", sizeof(void*) * 8);
    ScenePrintf("Diagnostic only. No game injection or registry changes.\n");
    uint32_t count = 0;
    if (!check(xrEnumerateInstanceExtensionProperties(nullptr, 0, &count, nullptr), "Enumerate extensions")) return 1;
    std::vector<XrExtensionProperties> extensions(count, {XR_TYPE_EXTENSION_PROPERTIES});
    if (!check(xrEnumerateInstanceExtensionProperties(nullptr, count, &count, extensions.data()), "Read extensions")) return 1;
    bool supported = false;
    for (auto& ext : extensions) if (!strcmp(ext.extensionName, XR_KHR_D3D11_ENABLE_EXTENSION_NAME)) supported = true;
    if (!supported) { ScenePuts("D3D11 extension unavailable."); return 2; }
    const char* enabled[] = {XR_KHR_D3D11_ENABLE_EXTENSION_NAME};
    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(ci.applicationInfo.applicationName, "Fallout3VR Diagnostic");
    ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
    ci.enabledExtensionCount = 1;
    ci.enabledExtensionNames = enabled;
    if (!check(xrCreateInstance(&ci, &instance), "Create instance")) return 3;
    struct Cleanup { ~Cleanup() { if (instance) xrDestroyInstance(instance); } } cleanup;
    XrInstanceProperties props{XR_TYPE_INSTANCE_PROPERTIES};
    if (!check(xrGetInstanceProperties(instance, &props), "Runtime properties")) return 3;
    ScenePrintf("Runtime: %s\n", props.runtimeName);
    XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};
    si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrSystemId system = XR_NULL_SYSTEM_ID;
    if (!check(xrGetSystem(instance, &si, &system), "Find headset")) {
        ScenePuts("Connect the Quest using Link or Virtual Desktop and retry with the matching active OpenXR runtime."); return 4;
    }
    XrSystemProperties sp{XR_TYPE_SYSTEM_PROPERTIES};
    if (!check(xrGetSystemProperties(instance, system, &sp), "Headset properties")) return 4;
    ScenePrintf("System: %s; orientation tracking: %u; position tracking: %u\n", sp.systemName,
        sp.trackingProperties.orientationTracking, sp.trackingProperties.positionTracking);
    PFN_xrGetD3D11GraphicsRequirementsKHR requirements = nullptr;
    if (!check(xrGetInstanceProcAddr(instance, "xrGetD3D11GraphicsRequirementsKHR", reinterpret_cast<PFN_xrVoidFunction*>(&requirements)), "Get graphics function")) return 5;
    XrGraphicsRequirementsD3D11KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
    if (!check(requirements(instance, system, &req), "Graphics requirements")) return 5;
    ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return 6;
    ComPtr<IDXGIAdapter1> selected;
    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> adapter;
        if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) return 6;
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(adapter->GetDesc1(&desc))) return 6;
        if (desc.AdapterLuid.LowPart == req.adapterLuid.LowPart && desc.AdapterLuid.HighPart == req.adapterLuid.HighPart) { selected = adapter; break; }
    }
    if (!selected) { ScenePuts("Required GPU not found."); return 6; }
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    D3D_FEATURE_LEVEL level{};
    D3D_FEATURE_LEVEL candidates[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    std::vector<D3D_FEATURE_LEVEL> levels;
    for (auto candidate : candidates) if (candidate >= req.minFeatureLevel) levels.push_back(candidate);
    if (levels.empty()) return 7;
    HRESULT hr = D3D11CreateDevice(selected.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels.data(), static_cast<UINT>(levels.size()), D3D11_SDK_VERSION, &device, &level, &context);
    ScenePrintf("Create D3D11 device: 0x%08lx\n", static_cast<unsigned long>(hr));
    if (FAILED(hr)) return 7;
    XrGraphicsBindingD3D11KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};
    binding.device = device.Get();
    XrSessionCreateInfo sci{XR_TYPE_SESSION_CREATE_INFO};
    sci.next = &binding;
    sci.systemId = system;
    XrSession session = XR_NULL_HANDLE;
    if (!check(xrCreateSession(instance, &sci, &session), "Create graphics session")) return 8;
#ifdef VR_SCENE
    int sceneResult = RunScene(instance, system, session, device.Get(), context.Get());
#endif
    XrResult destroyed = xrDestroySession(session);
    if (!check(destroyed, "Destroy session")) return 9;
#ifdef VR_SCENE
    return sceneResult;
#else
    ScenePuts("PASS: OpenXR graphics session created. Rendering and actual 6DoF motion are NOT tested.");
    return 0;
#endif
}
