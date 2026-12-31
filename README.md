# UYA Arena Overhaul

<img src="icon.png" alt="UYA Arena Overhaul icon" width="96">

**Version 1.0.1 · by SternalJet**

[Download 1.0.1](https://github.com/SternalJet/uya-arena-overhaul/releases/tag/v1.0.1) · [Changelog](CHANGELOG.md)

Welcome back to Annihilation Nation! **UYA Arena Overhaul** adds five new challenges to the arena in **Ratchet & Clank: Up Your Arsenal** on OpenRAC. Fight through flooded arenas, stack modifiers, and try your luck in a 100-round Gauntlet for a million bolts. When you want the original arena back, it's one button away.

## ⚠️ Back up your saves first

Close the game and copy this folder somewhere safe before installing:

`%LOCALAPPDATA%\openrac\memcard\SCUS_973.53`

The mod adds and removes real bolts from your game save. Its own win records and interrupted runs are kept separately in `%LOCALAPPDATA%\openrac\mod-data\uya-arena-overhaul\`. Back up that folder too if you want to restore both together.

## Playing: Retail and Modded

1. Go to the Annihilation Nation arena and open the **Challenges** menu.
2. Press **C** on the keyboard, or click **L3** (the left stick) on a controller, to switch between **Modded** and **Retail**. If you changed your L3 keyboard binding, use your new key.
3. In **Modded**, pick a challenge, choose your modifiers, and select **START CHALLENGE**. Double or Nothing then asks you to place a bet.
4. Switch back to **Retail** from the same menu whenever you want to play the original challenges.

The mod opens in Modded by default. Its wins are counted separately from your original arena wins.

## The challenges

| Challenge | Rounds | Base prize (x1.00) |
|---|---:|---|
| Ammo Karma | 25 | 150,000 bolts |
| Mod Roulette | 25 | 200,000 bolts |
| Pay to Spray | 25 | 300,000-bolt starting pot, up to 375,000 |
| Double or Nothing | 25 | 175,000 bolts, plus bet winnings of up to 650,000 |
| SternalJet Gauntlet | 100 | 1,000,000 bolts |

In each of the four 25-round challenges, **rounds 10, 20 and 25 flood the arena** with enemies from all six cages.

### Ammo Karma

Ammo is scarce, so bring several guns and keep switching. Every gun starts at **25%** of its ammo capacity. Each kill gives one of your **other** guns another **10%**, and no gun can hold more than **50%**. Ammo pickups and vendor refills won't get you around this limit. **Bottomless Ammo is locked** in this challenge and turns off if you had it enabled. Your previous ammo is restored when the challenge ends normally.

### Mod Roulette

Every round rolls a random debuff: Double Damage, Low Ammo, or One-Hit Death. The prize uses the multiplier of the final round.

### Pay to Spray

You start with a **300,000-bolt pot**. Every gun shot takes bolts out of that pot, and each wrench kill puts up to **2,000 bolts** back in, to a maximum pot of **375,000**. Finish all 25 rounds to collect what's left, adjusted by your modifiers and the payout rules. Your shots spend from the pot, not from the bolts you're carrying.

The **on-screen POT counter** at the upper right, below your regular bolt counter, shows the current pot throughout Pay to Spray using the game's own HUD font. A red number briefly shows bolts spent by shooting (rapid-fire shots are added together), and a green number shows bolts earned from wrench kills. Below 25% of the starting pot (75,000 bolts), the counter turns orange and warns you to use your wrench. It turns red if the pot is empty.

Each weapon has a fixed cost per shot, based on its power and fire rate. Weapon upgrades don't change these costs.

| Weapon | Cost per shot |
|---|---:|
| RY3NO | 5,000 |
| Rift Inducer | 3,000 |
| Bouncer | 2,500 |
| Nitro Launcher | 2,000 |
| Agents of Doom | 2,000 |
| Flux Rifle | 1,500 |
| Miniturret Glove | 1,250 |
| Plasma Coil | 1,000 |
| Spitting Hydra | 1,250 |
| Infector | 1,000 |
| Shield Charger | 750 |
| Holo Shield Glove | 750 |
| Annihilator | 750 |
| Disc Blade Gun | 600 |
| Shock Blaster | 300 |
| Plasma Whip | 300 |
| Lava Gun | 175 |
| N60 Storm | 150 |
| OmniWrench | Free |
| Suck Cannon, Qwack-O-Ray | Free (no ammunition used) |

Using guns for most of a 25-round run should drain about **50–70%** of the starting pot. Switch to your wrench whenever it's safe to keep more of the prize.

### Double or Nothing

> **⚠️ This challenge bets your REAL bolts.** Before starting, you choose to bet **10%, 25% or 50%** of the bolts on your save. Those bolts are taken immediately. If you die or quit, they're gone. If the game crashes while a bet is pending, that bet is settled as a **loss** the next time you load that save and reach the arena terminal.

Win all 25 rounds and you receive the 175,000-bolt base prize (adjusted by modifiers and repeat rules), plus bet winnings of **twice your bet × your multiplier**, capped at **650,000 bolts**.

### SternalJet Gauntlet

The ultimate test: **100 rounds**, with a boss round every 10 rounds. You'll face Scorpio, Gary and Helen, along with special rounds and flooded arenas. **Round 100** throws all three bosses at you at once, with a crowd of enemies to help them.

- You can't pick modifiers here. **Rounds 1–50 have no modifiers (x1.00)**. From **round 51**, every round gets random roulette modifiers.
- Your payout uses the average multiplier across the rounds you cleared.
- On the **round 75 checkpoint**, press **L1** to cash out safely, or **R1** to bet the Gauntlet's payout. If you take that bet and win round 100, the payout doubles; if you fail, you get nothing from that run.

## Modifiers

Modifiers multiply together. **Buffs** make the fight easier and lower your multiplier. **Debuffs** make it harder and raise it. The total is always limited to **x0.50–x3.00**.

| Modifier | Type | Factor | Effect |
|---|---|---:|---|
| Double Damage | Debuff | x1.15 | You take double damage |
| Low Ammo | Debuff | x1.15 | Weapons use twice as much ammo |
| One-Hit Death | Debuff | x2.50 | Any damaging enemy hit kills Ratchet |
| Turbo | Buff | x0.90 | Faster running, strafing, wading and normal jumps; special moves keep their normal speed |
| Iron Ratchet | Buff | x0.90 | You take half damage |
| Nano Leech | Buff | x0.90 | Each of your kills restores 1 HP |
| Bottomless Ammo | Buff | x0.85 | Weapons don't use ammo; unavailable in Ammo Karma |

Using Double Damage and Iron Ratchet together cancels out their damage changes to your health, although both factors still count toward the multiplier. Two experimental modifiers, Armored Foes (x1.35) and Heavy Hitter (x0.85), exist in the mod but aren't offered in the menu or in roulette.

## Payout rules

Each challenge keeps its own record, and the results screen tells you why a payout was reduced.

- **First clear:** pays the full prize × your multiplier.
- **New best multiplier:** pays only the difference between the prize at your new multiplier and the prize at your previous best.
- **Repeats:** the first repeat clear at or below your best pays **33%**. Later repeats pay **10%**. Setting a new best multiplier starts this repeat count over.
- **Gauntlet partial runs:** reaching a new best round pays the improvement over the value of your previous best round. If you end at or below your previous best round, the first such partial run pays 33% of that run's value and later ones pay 10%. Finishing all 100 rounds uses the full-clear rules above.
- Other challenges pay nothing if you die or quit.
- Prizes are rounded to the nearest 100 bolts and can't take you past the game's bolt limit.

## Gauntlet crashes, deaths and quitting

- If the game **crashes** during the Gauntlet, you can resume from your saved round. You get **up to 2 resumes per run**.
- **Death** ends the run. You can't resume after dying.
- **Quitting mid-fight** counts as a quit, and the run can't be resumed.
- Upgrading from the 0.1.0 test version keeps your completed win records, but discards any unfinished 0.1.0 Gauntlet checkpoint without a payout. A pending Double or Nothing bet from that version is still settled as a loss.

## Install

Requires **Windows 64-bit (x86_64)**, the **USA NTSC** version of Up Your Arsenal, and an OpenRAC build with **mod API 1.43** or a compatible newer 1.x API.

1. Close the game and back up your saves.
2. Open the OpenRAC launcher, go to **Mods**, and select **Up Your Arsenal**.
3. Under **Add a mod**, choose **File** and select `uya-arena-overhaul-1.0.1-windows-x86_64.zip`, or just drop the zip onto the launcher. You don't need to unzip it.
4. Make sure **UYA Arena Overhaul** is turned on, then use **Play with mods** (or turn on the Mods switch). Purist mode starts the game without mods.

**Manual install:** extract the zip into a folder named `uya-arena-overhaul` inside `%USERPROFILE%\OpenRAC\active\rac3\data\plugins\`, or the same place in your custom install folder, so that `openrac-mod.json` is directly inside that folder. The launcher method is recommended because it also registers the mod as enabled.

## Update and uninstall

- **Update:** close the game and add the new zip the same way. Your settings and win records stay.
- **Uninstall:** close the game, open **Mods** for Up Your Arsenal, open the menu for **UYA Arena Overhaul**, and choose **Remove**. For a manual install, delete `active\rac3\data\plugins\uya-arena-overhaul\` from your install folder.
- Removing the mod keeps your win records and any pending bet in `%LOCALAPPDATA%\openrac\mod-data\uya-arena-overhaul\`. If you back those up or no longer need them, you can delete that folder yourself. Deleting it resets your challenge records and first-clear status.

Turn off the HUD and modifier badges under the mod's settings in the launcher if you prefer a cleaner screen.

## Known limitations

- **Windows x86_64 only.** This release has no builds for Linux, macOS or Android.
- **USA NTSC only.** PAL and other versions aren't supported.
- Requires mod API 1.43. An older OpenRAC launcher may say the mod needs a newer version.
- Tested in single player; multiplayer hasn't been tested.
- The arena's overhead scoreboard can still show 10 rounds. The round counter at the bottom left shows the actual round.
- Only the Gauntlet can resume after a crash.
- Other mods that change the arena, player damage, ammunition or enemies may conflict.

## Screenshots

![Five new challenges in the Annihilation Nation arena](screenshots/01-modded-challenges.jpg)

![Pick modifiers to change the challenge and your reward](screenshots/02-modifiers.jpg)

![The final flooded round of Ammo Karma](screenshots/03-ammo-karma-flood.jpg)

![Pay to Spray shows the remaining pot and the cost of each shot](screenshots/06-pay-to-spray-pot.jpg)

![All three bosses in the SternalJet Gauntlet finale](screenshots/04-gauntlet-triple-boss.jpg)

![Results showing a reduced reward for a repeat clear](screenshots/05-results.jpg)

## Building

You need Windows, Visual Studio with **Desktop development with C++** (including CMake tools), and an [OpenRAC SDK](https://git.openrac.dev/OpenRAC/OpenRAC/src/branch/master/sdk) that supports mod API 1.43.

From this repository's folder, get the OpenRAC SDK into a neighboring `OpenRAC` folder:

```bat
git clone --depth 1 --filter=blob:none --sparse https://git.openrac.dev/OpenRAC/OpenRAC.git ..\OpenRAC
git -C ..\OpenRAC sparse-checkout set sdk
```

If you already have an OpenRAC checkout, use its `sdk\cmake` folder instead.

Open an **x64 Native Tools Command Prompt for Visual Studio**, go to this repository, and run:

```bat
build.cmd "..\OpenRAC\sdk\cmake"
```

This runs the core unit tests and builds the release mod. You can also run the commands separately:

```bat
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release "-DOpenRACMod_DIR=..\OpenRAC\sdk\cmake"
cmake --build build --config Release
python "..\OpenRAC\sdk\tools\package_mod.py" build\package\uya_arena_overhaul -o dist
```

The installable mod is in `build\package\uya_arena_overhaul\`. The last command creates an installable zip in `dist\`.

The developer test harness and developer menu are excluded by default. To include them in a separate development build, configure that build with `-DUYA_ARENA_DEV_HARNESS=ON`. The `build.cmd` script always builds a release with these features off.

## License

MIT. See [LICENSE](LICENSE). Report bugs in [GitHub Issues](https://github.com/SternalJet/uya-arena-overhaul/issues).
