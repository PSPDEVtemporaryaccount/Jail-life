# Jail-life — Beta 0.1.0

Jail-life is an offline PSP homebrew project written in C, targeting the **PSP-3000** first.

## Beta 0.1.0

This first technical prototype establishes the PSP application, a real-time 3D scene rendered with the PSP GU, and a basic camera controller. It is **not yet the complete story or prison game**.

### Current prototype
- Native PSP application written in C.
- Real-time 3D rendering through the PSP GU.
- Simple 3D room and placeholder character.
- Analog-stick camera orbit.
- START exits the prototype.
- No prerecorded cinematic video: the scene is rendered by the PSP itself.

### Planned next steps
1. Build the first playable cinematic sequence from the supplied Jail-life story.
2. Add character models, skeletal animation, facial expressions and dialogue.
3. Build the prison environment and player movement.
4. Add offline NPC routines, personalities and relationships, with simulation optimized for the PSP-3000's memory.

## Build

The GitHub Actions workflow builds `EBOOT.PBP` with the PSPDEV toolchain. Download it from the workflow run's **Artifacts** section and copy it to:

`/PSP/GAME/Jail-life/EBOOT.PBP`

## Controls
- Analog stick: orbit the camera.
- START: exit.

## Target
- PSP-3000 (primary target)
- PSP homebrew SDK / PSPSDK
- Offline
