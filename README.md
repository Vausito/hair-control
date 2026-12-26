# Hair Control

GTA VI single-player mod (VISE plugin), for game v1.0.2.1.

![Hair Control](screenshots/cover.png)

**Download:** see [Releases](../../releases) (`Hair-Control-1.1.0.zip`, with checksums).

![The same hairstyle, loose and tied up](screenshots/loose-and-tied.jpg)

![The prompt in the wheel, bottom right, on Outfits](screenshots/wheel-prompt.jpg)

Many hairstyles have two versions in the game, loose and tied up, but the game
chooses for you. With this mod, you choose, whenever you are on foot:

  * In the wheel, ITEMS tab, put the cursor on Outfits: a native prompt offers
    "Tie Up Hair" or "Untie Hair", with the game's sound and animation.
  * Or press L anywhere on foot, without opening the wheel.
  * Every button can be changed, keyboard and controller, and the prompt shows
    the button you picked.
  * The hair stays as you left it: after a change of clothes, a night's sleep,
    or a save and reload. If the game unties it, the mod ties it again. If you
    untie it, the game no longer ties it back at home.
  * Made for Lucia and Jason. The mod knows 41 compatible hairstyles for Lucia and
    20 for Jason.

It uses the game's own hair, so nothing is unlocked and no hairstyle is added.
Everything happens in memory while the game runs. No game file is modified, and
this download contains no game files, code or assets.

## What's new in 1.1.0

  * Hair you untied stays untied at home. Before, the game tied it again within a
    second.
  * The prompt in the wheel works with EatMe installed. Before, it was missing.

## Requirements

  * GTA VI v1.0.2.1, played on PC with a runner that loads VISE.
  * VISE with its ViceHook.dll (it is in the VISE package). Tested with VISE 0.9.0
    and 1.0.0.
    The Luau runtime is not needed.
  * Your own copy of the game.

Tested in game on LMB with Lucia and Jason, keyboard and DualSense controller. I
haven't tested VODKA or other runners myself. Feedback welcome.

## Install

Easy way:

1. Close the game and extract the whole zip anywhere.
2. Double-click Install.cmd. It looks for your LMB and VODKA installs (and other
   VISE runners), shows which ones have VISE, and installs where you choose.
   If yours is not listed, pick [B] and select the folder that contains
   vise_core.dll (VODKA: the vodka.exe folder; LMB: the bin folder).
   The installer is a plain PowerShell script (installer\install.ps1): it only
   copies the 2 files below, nothing else. On update it keeps your settings.

By hand:

1. Close the game.
2. Find your VISE folder: the one that contains vise_core.dll and plugins\
   (LMB: the bin folder; VODKA: the vodka.exe folder).
3. Copy the "plugins" folder from this zip into it, so you get:
   ```
   plugins\tie_up_hair.asi
   plugins\tie_up_hair.txt
   ```

## Settings

plugins\tie_up_hair.txt:

```
key=L            keyboard, anywhere on foot
pad=none         controller, anywhere on foot (example: pad=R3+DOWN)
wheel_key=none   keyboard, on the wheel's prompt
wheel_pad=none   controller, on the wheel's prompt (example: wheel_pad=DOWN)
```

In the wheel, "none" keeps the game's own button: the one that drops a weapon
(B / Circle, or Ctrl on LMB's keyboard). The file lists every name you can use.
Restart the game after changing it.

## Good to know

  * If a hairstyle has only one version, the prompt does not show, and L says so.
  * With a hat on, you may see no difference.
  * It does nothing in a vehicle or during a mission: missions keep the hair they
    want.
  * Once you untie a hairstyle, the game stops tying it at home. Tie it yourself to
    change that. To let the game decide again, close the game and delete
    plugins\tie_up_hair_choice.txt (this resets both characters).
  * The key is ignored in the pause menu, shops and the wardrobe, so you can type
    there safely.

## Uninstall

Close the game, run Install.cmd, pick your install and choose [R]emove. Or delete
by hand every file starting with plugins\tie_up_hair. If the hair is still tied up
afterwards, change hairstyle at the mirror.

## Files and logs

```
plugins\tie_up_hair.asi          the plugin (C++, source in src\)
plugins\tie_up_hair.txt          your settings
plugins\tie_up_hair_choice.txt   the hair you left tied or untied, written by the plugin
plugins\tie_up_hair.log          log, written by the plugin
```

The files and the log use the name of the button, Tie Up Hair.

If something does not work, tie_up_hair.log says what was found and changed. The
plugin checks the game's code before touching it; if the game is not the version
it expects, or another mod changed the same place, it leaves that part alone and
says so in the log.

## How it works

  1. Hair is a piece of the character's looks with a state: "base" (loose) or
     "tieup". The plugin changes the state, then asks the game to dress the
     character again, as the game's own scripts do.
  2. The wheel already has a prompt to drop a weapon. On Outfits it is unused, so
     the plugin fills it with its own text. PUT ON is not touched.
  3. If you pick another button for the wheel, its picture is in the plugin and is
     added in memory to the game's button icons.
  4. At home, a game script ties the hair by itself. It first asks which states the
     hairstyle has. If you untied that hairstyle, the plugin answers "none" to that
     script, so it leaves the hair alone. This is off during missions.

## Known limits

  * Only works with game version 1.0.2.1.
  * On the wheel's prompt: one button only (no combination).
  * The prompt and the messages are in English.
  * Mods that change the wheel's prompts or the button icons in the same places may
    conflict. The log says so. Tested together with EatMe, Extended Trunk Outfits,
    More Saved Outfits and Rename, Persistent Makeup and Kerosene.

## Building from source

Visual Studio 2022 (x64 tools): run src\build.bat, which produces
tie_up_hair.asi.

## Disclaimer

Fan-made, free, single-player only. Do not use online. Not affiliated with or
endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto and GTA VI
are trademarks of Take-Two Interactive. Use at your own risk.

License: MIT (see LICENSE). ViceHook SDK parts (MIT), native names (CC BY 4.0)
and key pictures by Kenney (CC0): see THIRD-PARTY.txt.
