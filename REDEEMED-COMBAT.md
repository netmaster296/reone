# Redeemed Combat (for reone)

A fork of [reone](https://github.com/modawan/reone), the free and open source reimplementation
of the engine behind Knights of the Old Republic I and II. reone is the work of the reone
project contributors and is licensed under the GNU General Public License, version 3 or any
later version (see `COPYING`); this fork is distributed under the same license.

This branch is based on reone `master` at commit `c34239522`. Everything below is added by the
fork and is not part of reone. Files changed or added by the fork: 2026-12-08 to 2026-12-09.

## What the fork adds

**Combo combat.** Attacks chain, and the chain follows the attacker's lightsaber form.

- A light attack advances a chain of three or four steps; the last step is a finisher.
- A heavy attack trades accuracy for damage, and hits harder the further the chain has got.
- An area attack strikes everyone hostile within reach for reduced damage, and costs Force
  points or waits out a cooldown.
- Soresu and Juyo have their own movesets for one-handed, dual-wield, double-bladed and unarmed
  fighting. Every other form, and the first game, uses a base moveset per weapon style.
- A Force power used mid-chain plays out in full, then the chain resets.
- A model that lacks a moveset's clip plays the ordinary attack animation instead; the chain and
  its bonuses still apply.

The game stays real-time with pause: orders queue and resolve in rounds as before.

**Gamepad play.** Left stick moves, right stick turns and zooms the camera, A is the default
action (a light attack in a fight), X is a heavy attack, A and X together are an area attack,
B clears one queued action, Y pauses, the shoulders change target, the triggers change leader
and toggle solo mode, Start opens the options, Back opens the map. On menus the left stick and
D-pad move a pointer, A clicks and B goes back.

## Turning it on

In `reone.cfg`, section `[Game Options]`:

```
Combo Combat=1
Gamepad=1
```

`Combo Combat` is off unless set; `Gamepad` is on unless set to 0. On the keyboard, heavy and
area attacks are on keys 8 and 9. Pad bindings can be changed in a `[Gamepad Bindings]`
section (for example `Heavy Attack=X`, `Area Attack=A+X`).

## State of the work

- The numbers (attack and damage modifiers, radius, costs, timing windows, dead zones) are
  provisional design values.
- The movesets are built from clips that ship with the games. Two area attacks and one heavy
  attack use stand-in clips, because no shipped clip fits.
- The chains have been checked in unit tests and in headless engine runs by their log lines.
  Nobody has yet reviewed how they look in the running game.
- The gamepad layer has been driven only by a virtual pad (headless runs and one windowed
  run). It has not yet been run with a physical controller.
- Unit tests: `test/game/combos.cpp`, `test/game/gamepad.cpp` and additions to the existing
  suites.

## Files

New: `include/reone/game/combos.h`, `src/libs/game/combos.cpp`, `include/reone/game/gamepad.h`,
`src/libs/game/gamepad.cpp`, their tests, and this file. Changed: the attack, cast and damage
code, the creature, module, party, player and camera classes, the game loop, the options and
the engine's start-up; `git diff c34239522` lists them all.
