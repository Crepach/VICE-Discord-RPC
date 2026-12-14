# VICE Discord RPC for VODKA

A Windows x64 mod that shows Grand Theft Auto VI in the desktop Discord client whenever it is running through VODKA. The card includes a session timer and reconnects if Discord restarts during play.

On GTA VI **1.0.2.1** with **VISE 0.5.2**, the card also shows Jason or Lucia, a nearby landmark or district, and the current activity. When you are in a known vehicle, it shows the model. For example, the English card can show **In a car · Bravado Banshee** and **Lucia · Washington Beach**. It also covers loading, pause, cutscenes, missions, swimming, and travel on foot. The card supports English and Russian. The default Discord application supplies the cover art and portraits.

## Installation

- [Quick install with prebuilt files](#quick-install-prebuilt-files)
- [Manual install from source](#manual-install-build-from-source)

### Quick install (prebuilt files)

1. Close the game and unzip the [Windows x64 build](downloads/Vodka-Discord-RPC-1.2.0-win64.zip?raw=1).
2. In VODKA, open **Mods → Open folder**. Copy `VodkaDiscordRPC.dll` and `VodkaDiscordRPC.exe` from the ZIP's `mods` folder into the folder that opens. Keep them together. The DLL starts the helper when VODKA launches the game.
3. If you want character, location, and vehicle details, [install VISE and copy the gameplay plugin](#install-vise-for-gameplay-details).
4. Open the desktop Discord client, turn on activity sharing in its privacy settings, and start the game through VODKA.

### Manual install (build from source)

1. On GitHub, select **Code → Download ZIP** and extract the source. If you prefer Git, clone the [original repository](https://github.com/Crepach/VICE-Discord-RPC).
2. Install **Visual Studio 2022 Build Tools** with the **Desktop development with C++** workload. Include the MSVC x64 compiler and a Windows SDK. [Microsoft's command-line build guide](https://learn.microsoft.com/en-us/cpp/build/building-on-the-command-line)
3. Open **x64 Native Tools Command Prompt for VS 2022**, change to the extracted source directory, and run the build script.

   ```bat
   build.cmd
   ```

4. Close the game. In VODKA, open **Mods → Open folder** and copy `dist/mods/VodkaDiscordRPC.dll` and `dist/mods/VodkaDiscordRPC.exe` there.
5. To enable gameplay details, [install VISE](#install-vise-for-gameplay-details) and use `dist/plugins/VodkaDiscordGameplay.asi` in the last step. Open desktop Discord with activity sharing enabled and start the game.

### Install VISE for gameplay details

1. Download and extract **VISE-Runner-Bundle-0.5.2-windows-x64.zip**. [VISE 0.5.2 release](https://github.com/letilav0/VISE/releases/tag/v0.5.2)
2. Run the bundle's `Install-VISE.cmd` and select the folder containing `vodka.exe`. The installer places `vise_core.dll` and the `plugins` folder alongside the runner.
3. Put `VodkaDiscordGameplay.asi` in that `plugins` folder. Use the copy from the prebuilt archive or the one you compiled in `dist/plugins`.
4. Launch GTA VI **1.0.2.1** through VODKA and load into Story Mode. Allow a few seconds for the Discord card to update.

## Updates and troubleshooting

- Upgrading from 1.0.x requires replacing the DLL and ASI and adding the EXE beside the DLL. In 1.1.0, the EXE handles Discord communication outside the game process.
- For the basic playing status, confirm that VODKA's **Console** reports the DLL as loaded and that the EXE is beside it.
- If gameplay details are missing, confirm the game version and look for `loaded plugin 'VodkaDiscordGameplay.asi'` in `vise.log` beside `vodka.exe`. If VISE or fresh gameplay data is unavailable, the card shows the basic game status.
- To disable the mod, close the game and toggle the DLL off in VODKA's **Mods** screen. To remove it, delete the two mod files from `mods` and the ASI from `plugins`.

## Configuration

For custom settings, copy `VodkaDiscordRPC.ini.example` beside the DLL, rename it to `VodkaDiscordRPC.ini`, and restart the game. Set `ShowActivity`, `ShowCharacter`, `ShowLocation`, `ShowVehicle`, or `ShowArtwork` to `0` to hide the corresponding field.

Set `Language=en` in the `[Discord]` section to force English, or `Language=ru` to force Russian. With `Language=auto` or no language setting, the card uses Russian on Russian-language Windows and English otherwise. Vehicle and place names keep the spelling in their catalogs.

The default public Application ID comes from GTA VI Rich Presence. To use your own card title, create an app and enter its Application ID in the INI. A custom app uses text and the timer. [Discord Developer Portal](https://discord.com/developers/applications) · [Upstream Application ID and art keys](https://github.com/michaelpopi1/GTA-VI-Rich-Presence/blob/00817a6c4f966450e9d326137672f568c4b47ceb/config.json)

The helper sends presence text and the session start time to desktop Discord over local IPC. Position data is used locally to resolve an approximate place name.

## License and credits

You may use, modify, fork, and redistribute the original mod free of charge. Public forks and redistributed copies must retain the license and link to **[Crepach/VICE-Discord-RPC](https://github.com/Crepach/VICE-Discord-RPC)**. See [LICENSE](LICENSE).

- VODKA provides the native mod loader. [VODKA mod documentation](https://github.com/skuza-oss/vodka#mods)
- The VISE headers and 329-entry vehicle catalog are from VISE v0.5.2 under MIT. [VISE SDK](https://github.com/letilav0/VISE/blob/v0.5.2/docs/abi.md) · [Vehicle catalog](https://github.com/letilav0/VISE/blob/v0.5.2/plugins/vise-menu/src/vehicle_catalog.hpp)
- Landmark data is by GTA DB and its contributors under CC BY 4.0. The included table was generated by gta6-rpc from that data. [GTA DB](https://map.gtadb.org) · [Upstream attribution](https://github.com/ras-rap/gta6-rpc/blob/c05fa8dafc623c23e5941590df5e08aa734f0a1d/NOTICE.md) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- JSON for Modern C++ 3.12.0 is included under MIT. [nlohmann/json](https://github.com/nlohmann/json/tree/v3.12.0) · [Discord RPC protocol](https://docs.discord.com/developers/topics/rpc)

Third-party notices are in [licenses/](licenses/).
