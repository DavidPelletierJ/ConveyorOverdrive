# Conveyor Overdrive

Sliders for the speed and build cost of the game's own Mk.1 to Mk.6 conveyor belts and lifts, up to 10,000 items per minute.

| Tier | Normal speed | Slider (items per minute) | Default |
|---|---|---|---|
| Mk.1 | 60 | 100 – 1,000 | 100 |
| Mk.2 | 120 | 500 – 2,000 | 500 |
| Mk.3 | 270 | 1,000 – 5,000 | 1,000 |
| Mk.4 | 480 | 2,000 – 7,500 | 2,000 |
| Mk.5 | 780 | 3,000 – 10,000 | 3,000 |
| Mk.6 | 1,200 | 4,000 – 10,000 | 4,000 |

- A tier's belt and lift share one speed slider and one cost slider. Cost goes from 1x (normal) to 10x.
- The sliders are under **Mod Savegame Settings**, in the pause menu and when starting a new game. Each save has its own values.
- Changing a speed also changes the belts and lifts you already built.

## How it works

The game moves belt items once per frame. On a very fast belt, items would jump too far in one go and get lost, and the building at the end only takes one item per frame. This mod moves fast belts in several small steps per frame instead, and lets the splitters, mergers and machines at their ends keep up. Belts that are slow enough at your frame rate are left to the game, so they cost nothing extra.

Belts where nothing is moving, because they are empty or backed up, skip the extra steps until something moves again. In a factory with about 3,700 fast belt lines, all at the highest speed, that brought the cost down from about 4 ms to under 1 ms per frame.

This approach comes from [Hyperbelt](https://github.com/josh-tf/hyperbelt) by Josh Bowden. See [THIRD_PARTY.md](Resources/THIRD_PARTY.md).

## Notes

- Don't use it together with Enhanced Conveyors, Speedy Belt or Hyperbelt. They change the same belts.
- Machines still only make and use items at their own speed.
- Modded buildings that take items from belts in their own way may only take one item per frame.
- Dismantling a belt may give back its cost at the current slider setting, not at the one you built it with.
- Without the mod, belts go back to their normal speed and cost.
- Tested in single player, with 500 of 500 items arriving through splitters, mergers and lifts at the highest speed, also at 30 fps. Also tested in multiplayer on a Windows dedicated server.

## Changelog

- **1.0.1:** Builds for Windows dedicated servers. Tested in multiplayer.
- **1.0.0:** First release.
