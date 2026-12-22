# Extended Trunk Outfits

GTA VI single-player mod (VISE plugin), for game v1.0.2.1.

![Extended Trunk Outfits](screenshots/cover.png)

**Download:** see [Releases](../../releases) (`Extended-Trunk-Outfits-1.1.0.zip`, with checksums).

![Wardrobe: Add to trunk (9/15)](screenshots/trunk-wardrobe.jpg)

Your vehicle trunk only holds 5 outfits, 3 hats, 3 masks and 3 glasses. With this
mod it holds as many outfits as you want, from 5 to 200 (10 by default): saved,
story and bought outfits alike. And up to 30 hats, 30 masks and 30 glasses (10 of
each by default). The trunk is the same for all your vehicles, as in the base game.

  * Set the numbers in plugins\trunk_outfits.txt and restart the game.
  * Works with your existing save: what is already in the trunk stays there.
  * The counter shows the new limit ("Add to trunk (5/10)").
  * Outfits added beyond 5 are kept in your save and can be worn from any vehicle.

![10/10 eyewear in trunk](screenshots/trunk-eyewear.jpg)

![8/10 headwear in trunk](screenshots/trunk-headwear.jpg)

![Item wheel: 9 outfits from the trunk](screenshots/trunk-item-wheel.jpg)

Everything happens in memory while the game runs. No game file is modified, and
this download contains no game files, code or assets.


## Requirements
  * GTA VI v1.0.2.1, played on PC with a runner that loads VISE (LMB, VODKA, ...).
  * VISE (vise_core.dll and its plugins folder). The Luau runtime is not needed.
  * Your own copy of the game.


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
       plugins\trunk_outfits.asi
       plugins\trunk_outfits.txt


## Settings
plugins\trunk_outfits.txt:
    trunk_outfits=10        from 5 to 200 (the game: 5)
    trunk_accessories=10    from 3 to 30 (the game: 3): this many hats, this many
                            masks and this many glasses
Restart the game after changing them. Updating from 1.0? Your file is kept, and
the plugin adds the trunk_accessories line to it the first time the game starts.

Settings from an in-game menu (optional): add a settings_file line with the path of
the file your settings menu writes, and the plugin also reads trunk_outfits and
trunk_accessories there. Those values win over the ones above.
    settings_file=..\mods\my_menu.ini     full path, or from the plugins folder
With Native Settings, for example, give the path of the settings.ini it writes and
add this to a tab of NativeSettings.xml:
    <section label="Vehicle trunk">
      <row label="Outfits in the trunk" help="Applies the next time you start the game. The game holds 5."
           mode="restart" file="settings" key="trunk_outfits" kind="slider" default="10">
        <choice value="5" label="5 (game)" />
        <choice value="10" label="10" />
        <choice value="20" label="20" />
        <choice value="50" label="50" />
      </row>
      <row label="Hats, masks and glasses" help="Applies the next time you start the game. Number of each; the game holds 3."
           mode="restart" file="settings" key="trunk_accessories" kind="slider" default="10">
        <choice value="3" label="3 (game)" />
        <choice value="10" label="10" />
        <choice value="20" label="20" />
      </row>
    </section>

Lowering trunk_outfits deletes nothing: outfits above the limit stay in your save,
hidden until you raise it again. For hats, masks and glasses this should be the
same but was not tested: take the extra ones out of the trunk first.
Very high numbers were not tested in game (15 outfits and 10
glasses were); the menu gets long.


## Uninstall
Close the game, run Install.cmd, pick your install and choose [R]emove.
Or delete plugins\trunk_outfits.asi, .txt and .log by hand.
Outfits already in your trunk stay in your save. Without the mod the game shows
the first 5 only (the others come back if you install the mod again).
Hats, masks and glasses: take out those above 3 of each before removing the mod
(what happens to the extra ones was not tested).


## Files And Logs
  plugins\trunk_outfits.asi   the plugin (C++, source in `src/` here, `source` in the zip)
  plugins\trunk_outfits.txt   your settings
  plugins\trunk_outfits.log   log, written by the plugin

If something does not work, trunk_outfits.log says what was found and changed.
The plugin checks every place before writing; if the game's script is not the
one it expects (another game version, another mod changing the same script), it
writes nothing and says so in the log.


## How It Works
  1. The trunk limit is a rule in the game's "shared" script: a small capacity
     table (outfits: 5; hats, masks, glasses: 3), copied in 22 places. In each copy
     the plugin gives outfits one value and hats, masks and glasses another, and
     sets them to your numbers.
  2. The trunk slots live in your save as an array created with the limit of the
     time (5, or 3). When you store an item and the array is too short, the patched
     function makes a bigger one, copies your items into it and hands it back.
  3. It waits until the script has fully loaded (5 seconds unchanged in memory)
     before touching it, and patches again if the game reloads the script.


## Known Limits
  * Only works with game version 1.0.2.1.
  * Mods that also change the "shared" script in the same places may conflict.
    (Mirror Styles changes other places of the same script: both work together.)


## Changes In 1.1.0
  * New setting trunk_accessories: more hats, masks and glasses in the trunk (from 3
    to 30 of each, 10 by default). Outfits work as before.
  * Tested in game on LMB with 8 hats, 8 masks and 10 glasses: all shown in the
    wardrobe and at the trunk, and still there after a save and a full restart.
    Not tested on VODKA yet (1.0.0 was).


## Changes In 1.0.1
  * Fixed: the plugin searched the whole game memory every second, even when its work
    was done, and read past the end of memory regions. LMB and VODKA write each of
    those reads to their log (0xc0000005 at trunk_outfits.asi), which could cause
    stutter and huge logs. It now checks one known place and searches at most once a
    minute.
  * Fixed: the limit could go back to 5 if the game loaded its script again at another
    address.


## Building From Source
Visual Studio 2022 (x64 tools): run `src\build.bat`, which produces
trunk_outfits.asi. trunk_sites.h lists the script places: no game bytes, only
a hash of the original bytes (to recognise each place) and the bytes the mod
writes.


## Disclaimer
Fan-made, free, single-player only. Do not use online. Not affiliated with or
endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto and GTA VI
are trademarks of Take-Two Interactive. Use at your own risk.

License: MIT (see LICENSE.txt).
