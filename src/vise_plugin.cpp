#include "gameplay.h"

#include <windows.h>
#include <vise.h>
#include <game_ui.hpp>

#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <string_view>

namespace {
using namespace vodka_rpc;

const vise_host_api_v1* host{};
vise_handle_t tick_handle{};
ULONGLONG next_sample{};
using GetGameUi = int (VISE_CALL*)(void*, uint32_t);

using Cells = std::initializer_list<uint64_t>;

std::optional<vise_native_ctx_v1> invoke(std::string_view name, Cells args, uint32_t expected) noexcept {
    uint64_t hash{};
    if (host->resolve_native_name(host->ctx, {name.data(), name.size()}, &hash) != VISE_OK)
        return std::nullopt;

    vise_native_ctx_v1 call{};
    call.size = sizeof(call);
    call.arg_count = static_cast<uint32_t>(args.size());
    if (args.size())
        std::memcpy(call.args, args.begin(), args.size() * sizeof(uint64_t));
    if (host->invoke_native(host->ctx, hash, &call) != VISE_OK || call.return_count < expected)
        return std::nullopt;
    return call;
}

std::optional<bool> flag(std::string_view name, Cells args = {}) noexcept {
    if (const auto result = invoke(name, args, 1))
        return static_cast<uint8_t>(result->returns[0]) != 0;
    return std::nullopt;
}

bool in_mission() noexcept {
    const auto core = GetModuleHandleW(L"vise_core.dll");
    if (!core)
        return false;
    const auto get_ui = reinterpret_cast<GetGameUi>(GetProcAddress(core, "vise_core_get_gameui_api"));
    vise_gameui_api_v1 ui{};
    int32_t active{};
    return get_ui && get_ui(&ui, sizeof(ui)) && ui.available &&
           ui.version == VISE_GAMEUI_API_VERSION &&
           ui.size >= offsetof(vise_gameui_api_v1, mission_flag_get) + sizeof(ui.mission_flag_get) &&
           ui.mission_flag_get && ui.mission_flag_get(ui.ctx, &active) == VISE_OK && active != 0;
}

void sample_activity(Gameplay& state, uint64_t lo, uint64_t hi) noexcept {
    state.in_mission = in_mission();
    const auto in_vehicle = flag("PED::IS_PED_IN_ANY_VEHICLE", {lo, hi, 0, 0, 0});
    if (in_vehicle == true) {
        state.activity = Activity::InVehicle;
        const auto vehicle = invoke("PED::GET_VEHICLE_PED_IS_USING", {lo, hi, 0}, 2);
        if (!vehicle)
            return;
        const auto vehicle_lo = vehicle->returns[0];
        const auto vehicle_hi = vehicle->returns[1];
        if ((vehicle_lo || vehicle_hi) &&
            flag("ENTITY::DOES_ENTITY_EXIST", {vehicle_lo, vehicle_hi}) == true) {
            if (const auto model = invoke("ENTITY::GET_ENTITY_MODEL", {vehicle_lo, vehicle_hi}, 1))
                state.vehicle_model = model->returns[0];
        }
    } else if (state.in_mission) {
        state.activity = Activity::Mission;
    } else if (flag("PED::IS_PED_SWIMMING", {lo, hi}) == true) {
        state.activity = Activity::Swimming;
    } else if (in_vehicle == false) {
        state.activity = Activity::OnFoot;
    }
}

Gameplay sample() noexcept {
    vise_target_image_info_v1 image{};
    image.size = sizeof(image);
    if (host->target_image(host->ctx, &image) != VISE_OK ||
        !image.build.data || std::string_view(image.build.data, image.build.len) != "1.0.2.1")
        return {};
    int32_t has_natives{};
    if (host->query_capability(host->ctx, {"natives", 7}, &has_natives) != VISE_OK || !has_natives)
        return {};

    if (flag("DLC::GET_IS_INITIAL_LOADING_SCREEN_ACTIVE") == true ||
        flag("DLC::GET_IS_LOADING_SCREEN_ACTIVE") == true)
        return {{Activity::Loading}};
    if (flag("MISC::_GET_PAUSE_STATE_FLAGS") == true)
        return {{Activity::Pause}};
    if (flag("ANIMSCENE::_IS_CUTSCENE_PLAYING") == true)
        return {{Activity::Cutscene}};

    const auto ped = invoke("PLAYER::PLAYER_PED_ID", {}, 2);
    if (!ped)
        return {};
    const auto lo = ped->returns[0];
    const auto hi = ped->returns[1];
    if ((lo == 0 && hi == 0) || flag("ENTITY::DOES_ENTITY_EXIST", {lo, hi}) != true)
        return {};

    Gameplay state{};
    sample_activity(state, lo, hi);
    if (const auto character = invoke("PLAYER::_GET_PLAYER_CHARACTER_HASH", {0}, 1)) {
        switch (static_cast<uint32_t>(character->returns[0])) {
        case 0x072B3FF4: state.character = Character::Jason; break;
        case 0xD058819F: state.character = Character::Lucia; break;
        }
    }

    // RAGE packs x/y in the first return cell and z in the second.
    if (const auto pos = invoke("ENTITY::GET_ENTITY_COORDS", {lo, hi, 1}, 2)) {
        const auto xy = pos->returns[0];
        state.x = std::bit_cast<float>(static_cast<uint32_t>(xy));
        state.y = std::bit_cast<float>(static_cast<uint32_t>(xy >> 32));
        const auto z = std::bit_cast<float>(static_cast<uint32_t>(pos->returns[1]));
        state.has_position = std::isfinite(state.x) && std::isfinite(state.y) &&
                             std::isfinite(z) && (state.x != 0 || state.y != 0 || z != 0);
    }
    return state;
}

void publish(HMODULE dll, const Gameplay* state) noexcept {
    const auto current = reinterpret_cast<PublishV2>(GetProcAddress(dll, publish_v2_name));
    if (current) {
        current(state);
    } else if (const auto legacy = reinterpret_cast<PublishV1>(GetProcAddress(dll, publish_v1_name))) {
        legacy(state);
    }
}

void VISE_CALL on_tick(void*, double) {
    const auto now = GetTickCount64();
    if (now < next_sample)
        return;
    next_sample = now + 1500;
    if (const auto dll = GetModuleHandleW(module_name)) {
        const auto state = sample();
        publish(dll, &state);
    }
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api, vise_plugin_info_v1* info) {
    if (!vise_host_compatible(api))
        return VISE_ERR_ABI_MISMATCH;
    // VISE supplies a zero-initialized output struct. The plugin sets its size.
    if (!info)
        return VISE_ERR_INVALID_ARG;

    constexpr std::string_view name = "Vodka Discord Gameplay";
    constexpr std::string_view version = "1.1.0";
    constexpr std::string_view author = "Vodka Discord RPC";
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR,
             {name.data(), name.size()}, {version.data(), version.size()}, {author.data(), author.size()}};
    host = api;
    next_sample = 0;
    return host->register_tick(host->ctx, &on_tick, nullptr, &tick_handle);
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api) {
    api->unregister_tick(api->ctx, tick_handle);
    if (const auto dll = GetModuleHandleW(module_name))
        publish(dll, nullptr);
}
