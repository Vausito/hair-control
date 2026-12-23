// The part of the ViceHook SDK this mod uses (https://github.com/0x000NULL/vicehook, MIT, Copyright (c) 2026 Ethan Aldrich: see THIRD-PARTY.txt),
// cut down to the few functions and natives needed. ViceHook.dll comes with VISE. Names of natives: GTA VI NativeDB (CC BY 4.0).
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <type_traits>
#ifdef VICEHOOK_BUILDING  // the test bench plays ViceHook's part
#define VH_API extern "C" __declspec(dllexport)
#else
#define VH_API extern "C" __declspec(dllimport)
#endif
VH_API void scriptRegister(HMODULE module, void (*main)());  // main is a fiber on the game's script thread: loop forever, scriptWait() each time
VH_API void scriptUnregister(HMODULE module);
VH_API void scriptWait(DWORD ms);
VH_API void nativeInit(uint64_t id);
VH_API void nativePush64(uint64_t cell);
VH_API uint64_t* nativeCall();
VH_API BOOL nativeExists(uint64_t id);
typedef void (*KeyboardHandler)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);
VH_API void keyboardHandlerRegister(KeyboardHandler handler);
VH_API void keyboardHandlerUnregister(KeyboardHandler handler);
struct VhPad { WORD buttons; BYTE leftTrigger, rightTrigger; SHORT thumbLX, thumbLY, thumbRX, thumbRY; };  // as XINPUT_GAMEPAD
static_assert(sizeof(VhPad) == 12, "VhPad");
VH_API BOOL getPadState(VhPad* out);
VH_API void showNotification(const char* utf8);
VH_API void* getGameBase();

struct Entity {  // a script reference, two cells; all zero: none
    uint64_t a = 0, b = 0;
    bool valid() const { return a || b; }
    bool operator==(const Entity& o) const { return a == o.a && b == o.b; }
};
static_assert(sizeof(Entity) == 16, "Entity");
typedef Entity Ped;

namespace vh {
template <typename T> inline void push(const T& v) {
    static_assert(sizeof(T) <= 16, "an argument is one or two cells");
    if constexpr (std::is_same_v<T, bool>) nativePush64(v ? 1 : 0);
    else { uint64_t c[2] = {0, 0}; std::memcpy(c, &v, sizeof(T)); nativePush64(c[0]); if constexpr (sizeof(T) > 8) nativePush64(c[1]); }
}
template <typename R, typename... A> inline R invoke(uint64_t id, A... args) {
    nativeInit(id); (push(args), ...); uint64_t* ret = nativeCall();
    if constexpr (std::is_same_v<R, bool>) return (ret[0] & 0xFF) != 0;
    else { R out{}; std::memcpy(&out, ret, sizeof(R)); return out; }
}
}
namespace PLAYER { static inline Ped PLAYER_PED_ID() { return vh::invoke<Ped>(0x6471F11FF69D8A77ull); } }
namespace ENTITY {
static inline BOOL DOES_ENTITY_EXIST(Entity e) { return vh::invoke<BOOL>(0xD1F0E9882BD42914ull, e); }
static inline BOOL IS_ENTITY_DEAD(Entity e) { return vh::invoke<BOOL>(0x18AFB44582A4E077ull, e); }
}
namespace PED { static inline BOOL IS_PED_IN_ANY_VEHICLE(Entity p, BOOL a, BOOL b, BOOL c) { return vh::invoke<BOOL>(0xE2DA35F466854298ull, p, a, b, c); } }
namespace PERSCHAR {
static inline Entity VI_GET_PERSISTENT_CHARACTER(uint32_t who) { return vh::invoke<Entity>(0xCFF4391AEED220A9ull, who); }
static inline Entity _GET_PERSCHAR_PED_INDEX(Entity c) { return vh::invoke<Entity>(0x9351E011CE38F58Eull, c); }
}
namespace STREAMING { static inline BOOL IS_PLAYER_SWITCH_IN_PROGRESS() { return vh::invoke<BOOL>(0xAD6886E212DF34E0ull); } }
namespace CAM {
static inline BOOL IS_SCREEN_FADED_IN() { return vh::invoke<BOOL>(0x0430B50DC8065BD9ull); }
static inline BOOL IS_GAMEPLAY_CAM_RENDERING() { return vh::invoke<BOOL>(0xB7CB1BED799F158Eull); }
}
