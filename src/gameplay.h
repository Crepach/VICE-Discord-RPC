#pragma once

#include <cstdint>

namespace vodka_rpc {
inline constexpr wchar_t module_name[] = L"VodkaDiscordRPC.dll";
inline constexpr char publish_v1_name[] = "VodkaDiscordRPC_PublishV1";
inline constexpr char publish_v2_name[] = "VodkaDiscordRPC_PublishV2";

enum class Activity : uint32_t {
    Unknown, Loading, Pause, Cutscene, Mission, InVehicle, Swimming, OnFoot
};
enum class Character : uint32_t { Unknown, Jason, Lucia };

struct GameplayV1 {
    Activity activity{};
    Character character{};
    float x{};
    float y{};
    uint32_t has_position{};
};

struct Gameplay : GameplayV1 {
    uint64_t vehicle_model{};
    bool in_mission{};
};

using PublishV1 = void (__cdecl*)(const GameplayV1*) noexcept;
using PublishV2 = void (__cdecl*)(const Gameplay*) noexcept;
}
