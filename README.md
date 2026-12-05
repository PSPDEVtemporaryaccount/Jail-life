# Jail-life — Beta 0.2.0

Jail-life is an offline PSP homebrew project written in C for the PSP-3000 and PPSSPP.

## Beta 0.2.0 — rebuilt cinematic foundation

This version replaces the previous 3D prototype with a deliberately simple 2D PSP GU renderer. Every frame is drawn again in the main loop; the cinematic no longer depends on the old 3D camera, depth buffer, or matrix state.

The cinematic currently includes:
- A living-room opening with the protagonist and a television.
- The breaking-news report drawn **inside the television screen**.
- Animated character movement during the arrest, interrogation, courtroom and prison-transfer scenes.
- The supplied story beats and French subtitles.
- A PSP on-screen keyboard prompt for the player's name before the cinematic.
- CROSS to replay after the cinematic and START to exit.

## Important test status

A successful GitHub Actions build confirms compilation and artifact creation only. It does not prove runtime behavior on a physical PSP or PPSSPP. This rebuild must still be tested on-device before its visuals, OSK flow, timing and controls can be called verified.

## Build and install

GitHub Actions builds `EBOOT.PBP`. Download the artifact named **Jail-life-Beta-0.2.0** from the workflow run, then place it at:

`/PSP/GAME/Jail-life/EBOOT.PBP`

## Controls

- CROSS: replay after the cinematic ends.
- START: exit.
- PSP OSK: enter the player name before the cinematic.

## Target

- PSP-3000 (primary)
- PPSSPP
- PSPSDK / PSPDEV toolchain
