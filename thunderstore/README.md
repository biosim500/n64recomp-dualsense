# DualSense Features

Adds PS5 DualSense support to **Starfox 64: Recompiled**.

| Feature | What it does |
|---|---|
| Adaptive triggers | Boost trigger has light resistance and rumbles like a turbine while boosting. Brake trigger is heavier. Both lock with a hard wall when the boost meter is empty. |
| Lightbar | Shows your shield: green → yellow → red. Pulses when shields are critical, flashes white on hits, blinks red when you go down. Resets to blue when the game closes. |
| Directional rumble | Hits on the left wing rumble the left side, right wing the right side. Also: laser shots, reflecting shots with a barrel roll, smart bombs, and a heartbeat at low shields. |
| HD haptics (USB only) | Uses the DualSense voice-coil actuators for detailed vibration. Falls back to classic rumble when unavailable. |
| Every level | Each level has its own effects: bosses, hazards, the Landmaster and Blue Marine, lock-on and charged shots, items, warp rings, countdowns, and both Venom routes and endings. |
| Radio on the controller | Optional second mod: Falco, Peppy, Slippy and the others talk through the DualSense speaker or a headset plugged into the controller. |

## Install

This package has three files. Put all of them in the game's `mods` folder:

- `sf64_dualsense.nrm`: main mod (triggers, lightbar, rumble, HD haptics)
- `n64recomp_dualsense.dll`: native library the main mod needs (Windows x64)
- `sf64_dualsense_radio.nrm`: optional radio mod (needs the main mod)

Then enable the mods in the in-game mod menu. Options for each mod are under **Configure**.

## Recommended setup

- **Connect the controller with a USB cable.** HD haptics and the controller speaker don't work over Bluetooth. Triggers, lightbar and classic rumble work either way.
- In Windows sound settings, **enable "Speakers (DualSense Wireless Controller)"**. Don't set it as the default device.
- Set the game's **rumble strength to 0** so the original rumble doesn't fight the mod's.
- If boost and brake feel swapped, change "Gatilhos adaptativos" (trigger layout) in the mod options.

## Notes

- Windows only, because of the native DLL.
- Mod options are currently in Portuguese.

---

## Português

Suporte ao DualSense para o **Starfox 64: Recompiled**:
- gatilhos adaptativos (boost e freio)
- lightbar com a cor do escudo
- vibração direcional e HD (por cabo USB)
- vozes do rádio no alto-falante do controle (mod opcional)

**Instalação:** copie os três arquivos para a pasta `mods` do jogo e ative os mods no menu de mods.

**Recomendado:**
- usar cabo USB;
- ativar "Alto-falantes (DualSense Wireless Controller)" no Windows, sem torná-lo o dispositivo padrão;
- colocar o `rumble_strength` do jogo em 0.
