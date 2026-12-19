# ![logo](https://raw.githubusercontent.com/azerothcore/azerothcore.github.io/master/images/logo-github.png) AzerothCore

# Pre-Nerf TBC module for AzerothCore

Restores the ~30% health and physical melee damage Blizzard removed from Burning Crusade raids and dungeons (Karazhan -> Sunwell Plateau) and from the outdoor world bosses Doom Lord Kazzak and Doomwalker in patch 3.0.2, by multiplying the values by ~1.43 (1 / 0.7) at runtime.

No permanent database changes, can be turned off with config.

Multipliers are configurable, so you can use this mod to nerf or overpower outland dungeons and raids however you like.

## Scope

Affected by creature entry (open-world maps):
- Doom Lord Kazzak (18728)
- Doomwalker (17711)

Affected by instance map ID (all creatures inside):
- Raids: Karazhan 532, Gruul's Lair 565, Magtheridon's Lair 544, Serpentshrine Cavern 548,
  Tempest Keep 550, Battle for Mount Hyjal 534, Black Temple 564, Zul'Aman 568, Sunwell Plateau 580.
- Dungeons: Hellfire Ramparts 543, Blood Furnace 542, Slave Pens 547, Underbog 546, Steamvault 545,
  Botanica 553, Mechanar 554, Arcatraz 552, Shadow Labyrinth 555, Sethekk Halls 556, Mana-Tombs 557,
  Auchenai Crypts 558, Old Hillsbrad Foothills 560, Magister's Terrace 585.

## Installation

1. Clone this repository into the modules folder of your AzerothCore installation
```
cd azerothcore/modules/
git clone https://github.com/abracadaniel22/mod-tbc-pre-nerf.git
```
2. Re-run `cmake`
3. Re-build the project. For more information, refer to the [AzerothCore Installation Guide](https://www.azerothcore.org/wiki/installation) and [Installing a Module](https://www.azerothcore.org/wiki/installing-a-module) pages.
4. Start worldserver. `PreNerfTBC.conf.dist` is copied to `PreNerfTBC.conf`.

## Configuration

Edit `PreNerfTBC.conf` (under `[worldserver]`):

```
PreNerfTBC.Enable = 1                  # 1 = on, 0 = off
PreNerfTBC.HealthMultiplier = 1.428571 # 1 / 0.7 restores pre-3.0.2 health
PreNerfTBC.DamageMultiplier = 1.428571 # 1 / 0.7 restores pre-3.0.2 physical melee damage
```

All values are read at runtime, so changing them and running `.reload conf` enables/disables or retunes the feature live with no database changes and no restart.

The default multiplier (1.428571) assumes `creature_template` is in the default post-3.0.2 (nerfed) state.

## mod-autobalance compatibility

This branch adds compatibility with [mod-autobalance](https://github.com/azerothcore/mod-autobalance) when it is
installed but disabled (`AutoBalance.Enable.Global = 0`).

Even when disabled, mod-autobalance still runs its creature hooks in every dungeon and raid, and writes max health
directly (bypassing the `UNIT_MOD_HEALTH` stat that this module buffs), reverting the restored health:

- On spawn, its `OnCreatureAddWorld` hook puts max health back to the value it recorded before this module's buff.
- After a creature dies and respawns, or when a player in the instance levels up, its `OnAllCreatureUpdate` hook
  resets the creature to its raw `creature_template` health.

To counter this, the module remembers each buffed creature's un-buffed max health and adds an
`OnAllCreatureUpdate` hook: when a buffed creature's max health is found set back to exactly one of those un-buffed
values, the buff is re-applied, keeping the current health percentage. Other changes to max health (for example, a
boss script splitting health between encounter members) are left alone.

With mod-autobalance enabled, its own scaling replaces this module's health buff.
