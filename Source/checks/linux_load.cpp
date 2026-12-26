// SPDX-License-Identifier: GPL-2.0-or-later
// Test the built Linux plugin through its public interface. No game install required.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include "extdll.h"
#include <meta_api.h>

static_assert(sizeof(void*) == 4, "Use the 32-bit GoldSrc ABI");
namespace fs = std::filesystem;

// Simulate a server exposing its own callbacks under the same names. The
// plugin must still return its own table to Metamod.
extern "C" int GetEntityAPI(DLL_FUNCTIONS*, int) { return 0; }
extern "C" int GetEngineFunctions(enginefuncs_t*, int*) { return 0; }

static void require(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "Linux plugin test failed at %s\n", what);
        std::exit(1);
    }
}

template<class T> static T entry(void* lib, const char* name) {
    void* address = dlsym(lib, name);
    require(address != nullptr, name);
    return reinterpret_cast<T>(address);
}

static unsigned registered, mapReads;
static unsigned memorySettings, logSettings;
static void alert(ALERT_TYPE, const char*, ...) {}

int main(int argc, char** argv) {
    require(argc == 2, "usage: linux_load /path/to/vulpine.so");
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        std::fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    // Never create logs, configs, or navigation data in a live installation.
    char tmp[] = "/tmp/vulpine-check-XXXXXX";
    require(mkdtemp(tmp) != nullptr, "create test directory");
    fs::current_path(tmp);
    const fs::path data = "tfc/addons/foxbot/tfc";
    fs::create_directories(data);
    for (const char* name : {"foxbot.cfg", "foxbot_names.txt", "foxbot_chat.txt", "foxbot_commanders.txt"})
        require(std::ofstream(data / name).good(), name);

    entry<META_INIT_FN>(lib, "Meta_Init")();
    enginefuncs_t engine{};
    engine.pfnCVarRegister = [](cvar_t* c) {
        if (!c || !c->name) return;
        ++registered;
        if (!std::strcmp(c->name, "vulpine_launch_memory")) {
            require(c->string && !std::strcmp(c->string, "1"), "launch history defaults on");
            ++memorySettings;
        }
        if (!std::strcmp(c->name, "vulpine_jump_log")) {
            require(c->string && !std::strcmp(c->string, "0"), "jump logging defaults off");
            ++logSettings;
        }
    };
    engine.pfnIsDedicatedServer = []() { return 1; };
    engine.pfnAlertMessage = alert;
    engine.pfnServerPrint = [](const char*) {};
    engine.pfnPrecacheModel = engine.pfnPrecacheSound = [](const char*) { return 1; };
    engine.pfnRandomLong = [](int32 low, int32) { return low; };
    engine.pfnRandomFloat = [](float low, float) { return low; };
    engine.pfnLoadFileForMe = [](char* filename, int* size) -> byte* {
        require(std::strcmp(filename, "maps/check.bsp") == 0, "BSP path");
        ++mapReads;
        *size = 0;
        return nullptr;
    };
    engine.pfnFreeFile = [](void*) {};
    globalvars_t world{};
    world.pStringBase = "\0check\0worldspawn";
    world.mapname = 1;
    world.maxClients = 32;
    world.deathmatch = 1;
    using Give = void (*)(enginefuncs_t*, globalvars_t*);
    entry<Give>(lib, "GiveFnptrsToDll")(&engine, &world);

    char version[] = META_INTERFACE_VERSION;
    mutil_funcs_t utility{};
    plugin_info_t* info = nullptr;
    require(entry<META_QUERY_FN>(lib, "Meta_Query")(version, &info, &utility) && info &&
            !std::strcmp(info->name, "Vulpine") && !std::strcmp(info->version, "1.0.2") &&
            !std::strcmp(info->ifvers, version) && info->loadable == PT_STARTUP, "plugin identity");

    META_FUNCTIONS hooks{};
    meta_globals_t meta{};
    DLL_FUNCTIONS game{}, before{}, after{};
    NEW_DLL_FUNCTIONS extra{};
    gamedll_funcs_t server{&game, &extra};
    require(entry<META_ATTACH_FN>(lib, "Meta_Attach")(PT_STARTUP, &hooks, &meta, &server), "attach");
    require(hooks.pfnGetEntityAPI != GetEntityAPI && hooks.pfnGetEngineFunctions != GetEngineFunctions,
            "local callback binding");
    require(hooks.pfnGetEntityAPI && hooks.pfnGetEntityAPI_Post &&
            hooks.pfnGetEntityAPI(&before, INTERFACE_VERSION) &&
            hooks.pfnGetEntityAPI_Post(&after, INTERFACE_VERSION) &&
            before.pfnGameInit && before.pfnSpawn && before.pfnStartFrame && after.pfnClientConnect,
            "game hooks");
    enginefuncs_t pre{}, post{};
    int api = ENGINE_INTERFACE_VERSION;
    require(hooks.pfnGetEngineFunctions && hooks.pfnGetEngineFunctions_Post &&
            hooks.pfnGetEngineFunctions(&pre, &api) && hooks.pfnGetEngineFunctions_Post(&post, &api) &&
            pre.pfnMessageBegin && pre.pfnCmd_Argv && post.pfnRegUserMsg, "engine hooks");

    before.pfnGameInit();
    require(registered >= 3 && meta.mres == MRES_IGNORED, "GameDLLInit");
    require(memorySettings == 1 && logSettings == 1, "register both Vulpine settings once");
    edict_t entity{};
    entity.v.classname = 7;
    before.pfnSpawn(&entity);
    require(meta.mres == MRES_HANDLED && mapReads == 1 && fs::is_directory(data / "waypoints"),
            "worldspawn and automatic navigation fallback");
    require(entry<META_DETACH_FN>(lib, "Meta_Detach")(PT_STARTUP, PNL_COMMAND), "detach");
    require(dlclose(lib) == 0, "close");
    fs::current_path("/");
    fs::remove_all(tmp);
    std::puts("Vulpine 1.0.2 Linux x86 plugin load, startup, map lookup, and detach passed.");
}
