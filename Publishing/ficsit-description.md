# Conveyor Overdrive

Are your machines outrunning your belts? Conveyor Overdrive gives the game's own **Mk.1 to Mk.6 conveyor belts and lifts** a speed slider each, up to **10,000 items per minute**. It's made for big factories and for mods with very fast machines.

There is nothing new to unlock or build. The belts and lifts you already have get faster too.

## Speed

A tier's belt and lift share one slider.

| Tier | Normal speed | Slider (items per minute) | Default |
|---|---|---|---|
| **Mk.1** | 60 | 100 – 1,000 | 100 |
| **Mk.2** | 120 | 500 – 2,000 | 500 |
| **Mk.3** | 270 | 1,000 – 5,000 | 1,000 |
| **Mk.4** | 480 | 2,000 – 7,500 | 2,000 |
| **Mk.5** | 780 | 3,000 – 10,000 | 3,000 |
| **Mk.6** | 1,200 | 4,000 – 10,000 | 4,000 |

## Build cost

Want to earn that speed? Each tier also has a cost slider, from **1x** (normal, the default) to **10x**.

## Where to find the sliders

Load your save, open the pause menu and go to **Mod Savegame Settings**, then pick **Conveyor Overdrive**. You can also set them when you start a new game. Every save has its own values.

## No lost items

Normally, very fast belts lose items, because the items jump too far in a single frame. This mod moves fast belts in several small steps per frame instead, and lets splitters, mergers and machines keep up.

Tested in single player with every slider at maximum: 500 out of 500 items arrived through splitters, mergers and lifts, also at 30 fps.

## Performance

Only belts that are actually moving items get the extra steps. Empty and backed-up belts cost next to nothing.

In a test factory with about 3,700 fast belt lines, all at maximum speed, the mod took less than 1 ms per frame at around 100 to 120 fps. Your results depend on your PC and on how many belts are moving. If you notice lag, lower the sliders of the tiers you use most.

## Good to know

- **Don't use it together with Enhanced Conveyors, Speedy Belt or Hyperbelt.** They change the same belts.
- Machines still only make and use items at their own speed.
- Modded buildings that take items from belts in their own way may only take one item per frame.
- Dismantling a belt may give back its cost at the current slider setting, not at the one you built it with.
- Be careful when you step on a belt at 10,000 items per minute. It moves at about 200 meters per second.
- **Uninstalling:** belts and lifts go back to their normal speed and cost.
- **Back up your save** before trying any new mod, this one included.

## Multiplayer and servers

Works in multiplayer and on **Windows dedicated servers**. Linux servers aren't supported yet.

## Credits

The way fast belts are moved in small steps is based on [Hyperbelt](https://ficsit.app/mod/Hyperbelt) by Josh Bowden (MIT license).

Source code: [GitHub](https://github.com/DavidPelletierJ/ConveyorOverdrive)

## Changelog

- **1.0.1:** Builds for Windows dedicated servers. Tested in multiplayer.
- **1.0.0:** First release.

Found a bug or have an idea? Leave a comment on this page.
