# What's new

Every version's notes, newest first. The downloads are on the
[Releases page](https://github.com/imyourhuckleberryponcho/Pokemon-XD-PC-Port/releases). What the port can do today, all in one
place: [FEATURES.md](FEATURES.md).

Optional mods (More Player Models, Pokemon Follow, Co-op: Player 2, Battle Tower, Safari Zone and mods by other people) are **not part of
these updates**. They are separate downloads: add them on the launcher's **Mods** page ("Add a mod (.zip)...", or the **Browse** tab).

## 0.10.1

- **Fix: the box grid showed Poke Balls** instead of the Pokemon. It now shows the same small pictures as the PC screen itself, shiny ones in their own colours, and an egg as an egg.
- **Ultra Burst has its own animation**: a golden crystal closes round Necrozma and breaks in beams of light. It used the Mega Evolution one before.
- **Fix: your own Pokemon models in battle.** They no longer stretch or tear when they move, and they no longer face backwards. Automatic rigging tied parts of the head and body to the base's tail and arms. Import the model again to get the better version. If you had turned it round by 180 degrees to make it face forward, set that back to 0.
- **Model Editor: the live view works with very detailed models.** It stayed empty for them before.
- **Pokémon XG: mods can add people and props with their own models.** XG's shared character file is laid out slightly differently and was refused, so such a mod showed a stand-in model instead.
- **Fix: shut in behind an open door.** A save from 0.9.21 or older, made in a room with an automatic door (the Purify Chamber's room in the HQ Lab, for example), could leave you behind an invisible wall in the open doorway after Continue. You can walk out now.
- **Fix: the free camera without pause flickered** back to the game's own camera about once a second.
- **Fix: Moongeist Beam and Sunsteel Strike no longer stop at Sturdy**, and they ignore Solid Rock, Filter, Heatproof, Dry Skin, Snow Cloak and Flower Gift too. So do the Z-Moves of Necrozma, Solgaleo and Lunala. Photon Geyser now ignores Abilities as in the games, and Core Enforcer no longer does (it only switches the Ability off after it hits). Online battles keep the old behavior for now, so 0.10.0 and 0.10.1 can still play each other.
- **Evolution moves** (Gen 7 rules with that generation's level-up moves): a Pokemon is offered its evolution move whenever it evolves, also by a stone, friendship or a trade. Eevee's evolutions learned nothing before, unless the level happened to match.
- **Fix: the cheats "Perfect IVs" and "Perfect EVs" did nothing for gifts and the starter.** They now count for every Pokemon you receive, except Shadow Pokemon. "Perfect EVs" and "Max out party" give 85 in each stat (510 in all, the most the game allows) instead of 100, so such a Pokemon is no longer refused by the VS rules. For the starter: open the cheat menu on the title screen and switch them on before you choose NEW GAME. Otherwise a New Game still starts with every cheat off.
- **Mod checker**: `level_up_moves` and `level_up_moves_add` are accepted as the guide writes them, and a wrong pair is named with its line. Texts for one language (`"#1234.fr"`) are accepted too.
- **Fix: fast-forward could stop the game on a phone** (and on a Mac) when many mods or extra Pokemon were loaded. The copy of the sound it makes no longer takes the game's own memory; if there is no memory for it, fast-forward simply goes on with sped-up music.

## 0.10.0

- Press X in Pokemon Storage to pick a box from the grid. Press Y on the summary screen to open that Pokemon's Pokedex entry. Optional move icons show which attacks use physical or special stats.
- New cheats fill empty PC slots by generation and level, heal the party or warp to a Poke Spot.
- **Ability Capsule** at Mt. Battle's prize desk (9,000 Poke Coupons, Enhanced with the Gen 4 rules or later): it changes a Pokemon to the other of its species' two normal Abilities. It is not used up when it can't do anything. Saves keep their item numbers.
- **Page dots on the Mt. Battle prize desk**: small dots under the title show how many pages the desk has and which one is open. Long names no longer touch their price there.
- Challenge runs can exclude Shadow Pokemon from the party, disable experience or evolution, and cap base stat totals.
- **Launcher: "Make a shortcut"** (next to Play, Windows and Linux) puts a shortcut on your desktop that starts the game at once with your disc. It keeps working after updates. How to add the game to Steam or ES-DE: [COMMAND_LINE.md](COMMAND_LINE.md).
- Randomizer codes now support shuffling Ball stock, vending machines and TM locations. Existing codes keep their original settings.
- **Short Exp. messages** (Settings, off by default): with "Exp. Share for the whole team" on, the Pokemon that battled are named as always and one line stands for the rest of the team. Level-ups and new moves are still shown. The experience is the same.
- The randomizer can change what each Pokemon evolves into: random, or the same stage (a last stage stays a last stage). How it evolves stays. Off by default.

- **Field Pokémon in mods.** Scripts can ask `field_pokemon_limit()` how many models fit in memory, up to 22. Use `field_pokemon_budget()` to scale decorative crowds to 100%, 75% or 50% as performance changes. The budget stays at 100% for deterministic runs, replays and online play.

- **Mod Tools: Models and room builder.** Preview a Pokemon model, make skin recipes, place room objects and camera keys, and try gift scripts without leaving the launcher.
- **Story camera and actor paths.** A story mod can play a camera move and a decorative actor's path when you enter a room (`scene_on_entry`, `story_scene`). A skip finishes the scene once; a warp or battle gives the camera and controls back.
- Battle recordings that were ended by a developer command (forced win or loss) are discarded instead of kept as a broken replay.
- **Gen 7 battles on new and existing saves** now let you use a Z-Move once per battle. Rebuild the Gen 5-7 pack, collect a free Z-Ring at Mt. Battle and give a matching crystal to a Pokemon. Press Z in the move menu and the list shows the Z-Moves' names, with "Z-" before a status move. The Mt. Battle desk sells every crystal from the start, the signature ones and Eevium Z too, and signature Z-Moves have their extra effects from Ultra Sun and Ultra Moon. The gold glow can be skipped with a button. Dusk Mane and Dawn Wings Necrozma can also use Ultra Burst: Ultra Necrozma has its own model, face and Neuroforce. Z-Moves work alongside custom Mega mods, and a Pokemon can change to a second form after Mega Evolution.
- **DS / 3DS trade** (launcher, Save page): bring a Pokemon in from a Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2 or White 2 save, or from X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun or Ultra Moon. You can also send one there, except to the Sun and Moon games: they sign their saves with a secret key. From the 3DS you need the plain file `main` that a save manager (Checkpoint, JKSM) exports. The save you choose is never changed: a sent Pokemon goes into a new file beside it (`<name>.traded.sav`, `main.traded`), which is the one to use from then on, and your XD save is backed up first. Tested with made-up saves only so far, so keep a copy of your save. [How to try it](SAVE_TRANSFERS.md#for-the-first-tester-a-real-save).
- **Fix: an online battle could fail to start** and go round in the VS menus instead. It now waits for each menu to be open.
- **Fix: a battle replay that needs other mods** now shows its message and closes. It wrote a crash report before.
- **Starting straight into your save** works on very slow PCs too. The game could miss the press on CONTINUE and leave you on the title menu.
- **Fix: Hyperspace Fury (Hoopa) always missed.** It now never misses. The same is true for moves that never miss when a mod gives them an effect of their own. In online rooms without Z-Moves it still misses, so battles against 0.9.21 to 0.9.24 stay in step. Battles you recorded with an older version play back as they were.
- **Fix: long move names no longer run into the frame or under the move icon** (the German PHOTONEN-GEYSIR with icons on): a Gen 4 to 7 name that is too wide is drawn a little narrower.
- **Fix: glowing Gen 6 and 7 Pokemon have their glow** (make the Ultra Sun / Ultra Moon models again to get it): Mega Banette, Black and White Kyurem, Xerneas, Celesteela, Litleo, Pyroar, Inkay, Malamar and Primal Kyogre were drawn without the light their pose switches on.
- **Fix: a Pokemon from a mod with a very detailed model could stop the game** when it came out of its ball, also in Mod Tools' "Test in battle".
- **Z-Moves and Ultra Burst online.** Rooms with the Gen 7 rules and teams from a save have a Z-Moves switch. Each player gets one Z-Move and one Ultra Burst a battle. Both players need 0.10.0 and a rebuilt Gen 5-7 pack. With the switch off, 0.9.21 to 0.9.24 can still join.

## 0.9.24

- **The Save page and the save editor no longer lag.** With mods or a texture pack installed, the launcher searched all of them again for every picture it drew. One large texture pack was enough to slow the whole page down. It now takes less than a thousandth of a second.
- **A crash while starting the game is fixed.** On a slow start the loading screen could ask for the current room before the game had one.
- **Linux, Mac and Android: a crash is fixed.** When the game noticed a small problem with a model, it was meant to carry on, but these versions could run into unrelated code and crash, for example when a following Pokemon left its ball.
- **The "stuck" alarm can't freeze the game any more.** When the game waited for a long time, writing the report about it could itself stop the game for good.
- **Built from the finished decompilation.** Every function of the original game is now matched, and this version is the first one built from it. It plays the same as before.
- **More Player Models 1.5.2** (a separate download) uses this version for Wes's and Rui's own Colosseum battle motions, a clean arm inside the Snag Machine and each hero's own walk after the Snag Machine is stolen. Make its models again to get them.
- **Mod makers: a boss with several lives in one battle.** `foe_phases` leaves a foe at 1 HP instead of knocking it out, shows a scene, fills its HP again and can change its moves, item and stats or turn it into a Shadow Pokemon.
- **Mod makers:** `item_evolutions` adds evolutions by using an item from the bag, `mod_shop` can also buy the player's items (`sell = true`), and a battle without a trainer opens and ends like a wild one and pays no prize money. Make interface 6 has new fields for battle bodies and their own motions.

## 0.9.23

- **Sound crackle fixed.** During play, the sound sometimes repeated a tiny piece (5 thousandths of a second) of what it had just played, several times a second in some rooms. You heard a light crackle over the music. This could happen on any computer. The game now makes every piece in time.
- **Better bug reports for sound.** An F10 report now holds `sound.txt`: gaps, clicks and repeated pieces in the last two minutes. It has numbers only, no recording.
- **Starting from RecompLauncher.** The port's own updater is now off there, because RecompLauncher installs the updates. Your saves, settings and mods stay exactly where they are, however you start the game. If an update from inside the port and one from RecompLauncher are both installed, the newer one starts.
- **RecompLauncher's page for the port** now shows what the PC needs, opens the right log, report and mod folders on Linux and Mac, and asks for the disc image in its current way.
- Thanks to **Xarishark** for the two pull requests these come from.

## 0.9.22

- **The last small stutter with a sound crackle at high resolutions.** The picture for the save thumbnails is now made small by the graphics card itself, so the game no longer handles a full-size picture every 1.3 seconds (0.9.21 made this shorter, but on some computers it was still long enough to hear).
- **Linux and Mac: the game no longer freezes when it starts again by itself** (New Game with the Gen 4 or Gen 5-7 Pokemon, a changed mod list, another save, a soft reset). On some computers the new copy stopped before its window opened, so it looked like a crash on START.
- **Android: a long message can always be closed.** A long list of mod warnings pushed the OK button off the screen, and the game could not be started. The text scrolls now, the button stays in sight, and A on a controller presses it.
- **The picture comes back after a mod saves the game.** In a mod's own mode, Save & Quit and then the same run again left the screen black.
- **Mods:** a room that brings all its own people no longer warns at 40 to 44 people; 44 is allowed.
- **Invisible walls after Continue.** Saving in some rooms, closing the game and choosing Continue brought back walls and doors the story had already opened: Greevil's glass wall, doors at the Cipher Lab and on Citadark Isle, and others. The save now keeps them open. A save made before this version still has them closed once: leave the room and come back in.

## 0.9.21

- **Stutter fixed at high resolutions.** Every 1.3 seconds the game takes a small picture for the save thumbnails; at 4x resolution and above that made one of the game's pictures late, a small regular hitch on any monitor. It is now made in the background.
- **Items that change a Pokemon's form (Gen 5-7 pack).** Each is at the prize desk's "Memories & Plates" page once you have caught its Pokemon. From the bag: the Gracidea (Shaymin), Prison Bottle (Hoopa), Meteorite (Deoxys, all four Formes), DNA Splicers (Kyurem with a Reshiram or Zekrom), N-Solarizer and N-Lunarizer (Necrozma with a Solgaleo or Lunala), Zygarde Cube (50% and 10%) and the four Nectars (Oricorio, used up). Held in battle: the Griseous Orb (Giratina's Origin Forme, stronger Dragon and Ghost moves) and Genesect's four Drives (Techno Blast's type). Moves follow the forms, for example Hoopa's Hyperspace Fury. For a fusion the partner has to be in your party, and it stays there. No pack has to be made again.
- **Big Root.** With the Gen 4 pack and Gen 4 to 7 rules the Mt. Battle prize desk sells the Big Root: its holder gets 30 percent more HP from draining moves, Leech Seed, Ingrain and Aqua Ring.
- **Free camera and slow motion together.** The free camera now moves smoothly in slow motion, and at 60 pictures a second and above; before, it moved only about 15 times a second at quarter speed.
- **Mega Evolution row in widescreen.** With menus at the picture's edges the row "Mega Evolution" stood beside its panel instead of inside it, and a Pokemon that Mega Evolved (or took a mod's second battle form) could show an empty circle in place of its face. Both fixed.
- **Mod pages fill their text box.** Text in a mod's message box uses three lines and ends at a sentence; a choice's own text is no longer cut off after two lines.
- **Online battles** require 0.9.21 on both sides (the Griseous Orb, the Drives and the Big Root change battles). Trades are not affected.
- **Mod makers: a copy of a pack move now does what the move does.** A move your mod adds with `"copy"` of a Gen 4 or Gen 5-7 pack move, or of another mod's move, keeps its special effect (Wide Guard protects, Fire Fang burns or flinches) instead of only hitting. Before, many effects were lost in the copy.
- **Mod makers: animations of moves the game already has.** `"animation"`, `"animation_attack"`, `"animation_damage"` and `"animation_status"` now also work on an existing move, by move name; a piece you do not name stays as it was. Before, only moves a mod adds could use them.
- **Mod makers: your own Shadow moves.** `"shadow": true` on a move your mod adds makes it a real Shadow move: super effective on Pokemon that are not Shadow Pokemon, no PP, and a Shadow Pokemon can have it in its list. Guide: docs/modding/add-pokemon-moves-items.md.
- **Mod makers:** a script file may be up to 512 KB (it was 256 KB).
- **Mod makers: bosses that choose their own moves.** The new script hook `battle.ai_move` lets a mod pick the move of a trainer's Pokemon (for example Rest at low HP). A move it does not know or can not use is refused.
- **Mod makers: what happens after a battle.** `start_battle(battle, { after = "function" })` runs a function of the mod as soon as the battle is over: a boss with several phases, a reward, a gauntlet. With `no_trainer = "RAYQUAZA"` the other side shows no trainer: a legendary Pokemon that fights alone, with its own moves and HP.
- **Mod makers:** `field_pokemon{...}` asked for once (when the room is ready) now shows the Pokemon, at the size asked for, and keeps it moving in its idle pose. Before, a script had to ask every frame.
- **Mod makers: an own shiny model.** `"shiny_model"` next to `"model"` gives a new Pokemon a second model for its shiny form.
- **Mod makers: your own stone for a Mega that exists already.** `"kind": "mega"` in `battle/special_actions.json` makes a held item of the mod start, for example, the pack's Mega Rayquaza, without Dragon Ascent. The stone counts before the move.
- **Mod makers:** a move that names the Fairy type in `type_chart` works in a playthrough without Fairy too (only that answer is left out).
- **Mod checker:** a mod's own model files (`models/x.pkx`) are no longer called unknown, and a new move that copies a move of the Gen 4 or Gen 5-7 pack is no longer a problem in a check without the packs.
- **Mod makers: two script calls.** `set_party_item(slot, item)` gives a party Pokemon an item to hold and `set_party_move(slot, place, move)` changes one of its moves, both without a screen.
- **Mod makers: a script can change what a move does for one battle.** `battle_tables` can now make a move act like another move (recoil, several hits, a stat change), pick who it hits, make a Shadow move physical or special, let it reach Fly / Dig / Dive, or cure its user. The game's own moves are back when the battle ends. See "for ONE battle, with rules" in the story scripts guide.

## 0.9.20

- **Mod checker: battle files are named as battle rules.** "Check this mod" listed a mod's `battle/` files (abilities, moves, items) as "story rooms, scripts or objects"; it now says "Changes battle rules". Checking a folder typed with a closing slash no longer gives false warnings about the mod's own `battle/` and `data/` folders.
- **Mega and Primal Pokemon are never drawn smaller than the Pokemon they came from.** A Mega with the same height as its base, or a little less (Mega Charizard Y, Mega Gengar), looked small next to it in battle. Now the model is made at least as big on screen as its base. Megas that were already bigger stay as they are. 22 models are made again (Mega Kangaskhan, Mega Pinsir, Mega Aerodactyl, Mega Mewtwo X, Mega Mewtwo Y, Mega Beedrill, Mega Ampharos, Mega Pidgeot, Mega Scizor, Mega Swampert, Mega Gardevoir, Mega Aggron, Mega Medicham, Mega Banette, Mega Absol, Mega Salamence, Primal Kyogre, Mega Alakazam, Mega Charizard X, Mega Charizard Y, Mega Gengar, Mega Blastoise): in the launcher, Extra assets, **Update models** makes just those (39 files), not the whole pack. Battles themselves are not touched.
- **Online battles** require 0.9.20 on both sides. Gen 4 to 7 battles now work out differently (a Mega Evolution's spent PP stays spent, Hurricane and similar moves hit a Pokemon flying up with Fly or Bounce). Trades are not affected.
- **Battle: "Attack rose sharply!" now comes after "Attack fell!".** When Intimidate (or a stat-lowering move such as Growl) hits a Pokemon with Defiant or Competitive, the Pokemon's own reply was shown BEFORE the words and picture of the drop; it now comes after, as in the main games (Gen 4 and later rules only; the battle itself is unchanged). A new check also proves that Dragon Tail and Circle Throw show their animation once against a trainer with several Pokemon.
- **Safer memory handling on 64-bit PCs.** The game's file streaming and the battle move cursor now pass memory addresses at full size instead of cutting them to 32 bits (needed for the native Apple Silicon work). Thanks to the contributor who sent this fix.
- **Gen 5-7 and Gen 4 Pokemon with ribbons or long tails moved wrongly (Sylveon, Seismitoad, Magmortar, Incineroar).** Sylveon's ribbons shot out as stretched spikes while it stood and now and then lifted the whole Pokemon off the ground (it looked like the hop in Pokemon-Amie); it now stands still and its ribbons swing. Seismitoad's head and tongue twisted oddly; they stay in place now. The same fix makes the tails of Marill, Lileep and other Pokemon move like in Ultra Sun / Moon. Magmortar's flame skin no longer slides across its body. Incineroar's belt shows its flames instead of being black. Ultra Sun / Moon models, converter 0.2.25: make the Ultra Sun / Moon packs again to see it.
- **Mod pages: B no longer answers a question early.** On a mod's page with a long text, B now turns the text windows like A. Before, B on the first window could close the page at once and pick the "back" answer, so a mod's offer could be turned down by the press that only meant to read on. B still goes back on the last window.
- **Pinning a model for a Gen 4 Pokemon.** A single Pokemon from the Gen 4 pack (Electivire and the others, No. 387 to 493) can now be pinned to the Battle Revolution or the Ultra Sun / Ultra Moon model in the Pokedex's Looks page and in the launcher; before, the game said it could not save the pin.
- **Pokemon XG: the Alolan Ninetales and Alolan Marowak pictures.** With a Gen 4 pack made from Battle Revolution, XG's two Alolan Pokemon showed the pictures of Furret and Venonat in the PC and the party list. XG's own pictures stay now.
- **Pokemon XG: Absol's box picture.** On XG, Absol's picture in the PC boxes and the party list of the PC was damaged whenever the game added pictures to XG's box picture file (the restored Venonat and Furret, the Gen 4 and Gen 5-7 Pokemon). It is whole again.
- **Pokemon XG: shiny Poke Spot Pokemon.** A shiny Pokemon that stands at the Cave, Rock or Oasis Poke Spot is shiny in the battle too (it only looked shiny on the field before).
- **Mod makers: more new battles.** Mods together can add up to 4096 new battles (it was 256), so large story mods no longer get "mods can add at most 256 rows to fight_encount_data".
- **Mod makers: checker.** `xd_mod_check` no longer says a move is "defined by this mod too" when `battle/moves.json` simply lists two different moves. It also reads `battle/special_actions.json` as the list it is, instead of saying "the file must hold one { } object".
- **Co-op: no more crash after a fight when Player 2 looks like a trainer.** If Player 2 had the same look as a trainer in the room (for example Player 2 as a Cipher Peon in Phenac City) the game could stop when the fight was over and you came back to the map. The shared model is now kept for as long as anyone on the map still shows it.
- **Stakataka now shows in battle.** Its model was too big for the game and the port quietly used another Pokemon's body instead. It is now slimmed down to fit (Ultra Sun / Moon models, converter 0.2.24: make the Gen 5-7 pack again to see it).
- **Eevee and its evolutions caught or given outside the story now say where you got them.** The summary page said "Obtained from <name>'s dad" for every Eevee, Vaporeon, Jolteon, Flareon, Espeon and Umbreon you own; that is now only said for the Eevee you start with (and its evolutions).
- **Aegislash and Mimikyu at the start of a battle.** As a safety step, a form from an earlier battle (Busted Mimikyu, Blade Forme Aegislash) is now forgotten when the next battle starts, whichever way the earlier one ended.
- **Battle fixes (Gen 4-7 rules).** A Pokemon that Mega Evolved keeps the PP its moves used after the battle (they went back to the old number). Phantom Force says "vanished instantly!". Hurricane, Sky Uppercut, Smack Down and Thousand Arrows hit a Pokemon that is up in the air from Fly. Dragon Tail and Circle Throw play their animation once. Drain Punch shows the HP-drain picture after its hit, like Giga Drain. Storm Drain, Lightning Rod, Download and Anger Point say and show the right stat ("raised its SP. ATK!", not Speed). Snow Warning shows the hail when it comes in. Sturdy says "<name> endured the hit!" when it holds on at 1 HP. Intimidate shows its Attack drop (not a rise) when Defiant or Competitive answer it.

## 0.9.19

- **Steadier 60 fps on fast screens (120 Hz and up).** The game no longer turns the in-between pictures off for a few seconds when a picture is late but the in-between step was quick; a short pause now only follows when that step was really slow, and it lasts a quarter of a second (half a second at most).
- **Saves inside a mod's room.** Continuing a save made in a room whose mod is now off or removed no longer loads into a missing place: the game says so first and names the mod. Switch the mod back on, or choose "Return to safety" to continue from the last room of the original game you were in (or the Pokemon HQ Lab on older saves). Nothing changes until you save, and the mod's saved data stays for when it is back. Mod makers: nothing to do, see docs/modding/rooms.md.
- **Long Pokemon names after evolving.** A Pokemon with a long Gen 5-7 name (Fletchinder, Crabominable and the like) that was never nicknamed now gets its new name when it evolves; before, Fletchinder became Talonflame but kept the name FLETCHINDER. Nicknames you gave are still kept.
- **Move descriptions cut off.** Gen 4-7 move descriptions that mods and the Pokedex read (for example Sticky Web) are now complete; they were cut at the second line break and could end in a stray letter.
- **Mod abilities that depend on a status (Marvel Scale, Guts).** `stat_mods` entries now take a `"when"` test about the owner (`has_status`, `user_status:burn`, ...) and also the stats accuracy and evasion, so "Defense x1.5 while it has a status problem" or "Attack x1.5 while statused" can be written as a mod ability. New ability key `ignore_burn` (the owner's burn does not halve its physical moves, as Guts does). Online: no change to the protocol.
- **Mod makers: Battle Sim lessons.** The mod checker no longer rejects `"text"` on an edited lesson row (`"#56": { "text": { "title": ... } }`), which the game already supported. A lesson has a new field `flag`: the story flag set when the player finishes it, as a number, a flag name or a flag your mod adds. Give each copied lesson its own, so finishing one does not mark the others done. The change-data guide now also shows how to look at one lesson (`--show deckdata_virtual "#56"`).
- **A second form after Mega Evolution (mods).** A mod can let a Pokemon change form again in battle, for example Mega Rayquaza to its own Ultimate Rayquaza: starting form + held item to a new form, once per battle for each limit name. It shows as a Change Form row next to Mega Evolution and keeps HP. Mod makers: `battle/special_actions.json`, see docs/modding/special-actions.md. Not available in online battles.

## 0.9.18

- **Other Modes on the title screen.** When a mod adds its own game mode, VS MODE becomes OTHER MODES and lists VS MODE, ONLINE and each mode the mods add. Without such a mod the title stays as it was. Mod makers: register a mode with `add_mode` (older registrations still work).
- Story mods can give boss Pokemon more HP for one battle (a boss with 700 or 2000 HP, for example): a team member in `set_trainer_team` or `lend_team` can now have its own `hp`. Your save is never touched.
- Story mods can give Pokemon with a held item and fixed IVs and EVs: `give_pokemon` takes a table of options (`item`, `ivs`, `evs`) at the end. Old calls work as before.
- **Smoother 60 fps:** a late game picture no longer drops the in-between pictures for 5 seconds. The pause after repeated late pictures is now 1 second and only grows when it happens again soon (up to 5 seconds on a PC that really cannot keep up).
- **Custom Mega Evolutions for mods.** A mod can add its own Mega form: a new species with a Mega Stone that the same mod adds. The stone holder gets the usual Mega command in battle and changes into the new species for the fight; the saved Pokemon stays the original. Needs the Gen 5-7 pack and the Mega Evolution rule. A stone wins over a move-triggered Mega, and Rayquaza's Dragon Ascent still works without the stone. See [Custom Mega Evolutions](modding/add-pokemon-moves-items.md#custom-mega-evolutions). Online battles are unchanged (mods must match in a room, as before).
- **Newer Pokemon from the start, also on XG.** The launcher's "New playthroughs start with" card now goes up to Gen 7 rules and Gen 1-7 Pokemon (when the packs are there), and the New Game screen starts with them. Pokemon XG keeps its own battle rules and Poke Spots and takes over the Pokemon choice. Mega Evolution is not a switch of its own: it comes on with the Gen 6 and 7 Pokemon, on XD and XG alike. The Modern preset on XG now picks the newest Pokemon your packs allow. Your choices are kept when you reload.
- **Modding guides:** checked against the game, with the missing story calls added, a new page "Making your own mode" and shorter pages for AI helpers. A check now makes sure every story call the game offers is named in the guides.

## 0.9.17

- **Online battles** require 0.9.17 on both sides. Gen 4 to 7 battles now work out differently (battle X-items, No Guard with one-hit KO moves, stat moves) and Gen 7 move tutors changed what teams can learn. Trades are not affected.
- **Battle Sim lessons from story menus.** A story mod's own choice menu can start a Battle Sim lesson, and a lesson can link each side to a named trainer. See the [menu example](modding/story-scripts.md#launching-a-battle-sim-lesson).
- **Co-op with story partners.** Player 2 keeps walking alongside Jovi, also with Pokemon Follow, and the story partner stays in the save. Player 2 recovers after a scripted move in the same room. Briefly unplugging and reconnecting a controller no longer switches Player 2 to automatic walking at once.
- **Android sound** starts smoothly (the sound system is filled before it plays), and a single short audio gap now leaves a much shorter silence.
- **Android second discs:** a second disc picked through the file picker (for Pokemon XG with a plain USA XD disc, or a mod's own disc) is now found and read.
- **Gen 7 move tutors:** under the Gen 7 rules, the Agate Village Move Tutor also teaches the Ultra Sun and Ultra Moon tutor moves once his last lessons unlock, to every Pokemon and form that can learn them there. Moves from a later generation need that generation's pack.
- **Gen 7 battle X-items** (X Attack, X Defense, X Speed, X Accuracy, X Sp. Atk) raise a stat by two stages under the Gen 7 rules.
- **No Guard** now also removes the miss chance of one-hit KO moves (Fissure, Sheer Cold and others). The level rules of those moves still apply.
- **Stat move messages:** String Shot and Sweet Scent (two stages from Gen 6), Minimize and Growth in sun now show the right stat message and respect Contrary and stat protection.
- **The Pokemon summary shows Hidden Power's real type**, also on the move list while you learn it.
- **Level caps:** Rare Candies can raise a Pokemon above the cap, up to level 100. Experience from battles still stops at the cap.
- **Bug reports** are lighter: sending one scrubs your name from big log files in small pieces instead of loading them whole.
- **Pokemon can learn up to 64 moves by leveling up.** Gen 4-7 rules keep the moves that used to drop out of longer lists. Mods can add moves without replacing the ones a Pokemon already learns.
- **Mods:** story mods can give a party egg (and hatch it in place), give a Pokemon three PP Ups on chosen moves, read a species' hidden ability, show a token balance and coin prices in the PC pick menu, and start Battle Sim lessons from their menus. Field Pokemon can be placed in finer steps, in height (jumps, swimming) and sideways.
- **Pyrite Game Corner 1.0.3** (separate download): works on Pokemon XG too (a plain USA XD disc is needed to build it).

## 0.9.16

- **Thunderstore updates** show up again after you restart the launcher. Mods installed with older versions are recognized automatically.
- **Online battles** require 0.9.16 on both sides.
- **Double battles** with Gen 4 to 7 rules now let Surf, Discharge, Lava Plume, Bulldoze and similar moves hit both opponents and your partner. Under Original rules, Surf still hits only the two opponents.
- **Slow motion** looks smoother at quarter, half and three-quarter speed with 60 fps or higher selected. The game draws extra pictures between each step of the action.
- **Pokemon Follow** remembers which Pokemon you picked when you rearrange your party and continue your save. Update the mod to 1.6.1.
- **Custom game modes** can bring you back to their own maps when you continue an older save. Their PC screens can show shiny colors, ribbons, forms and your party order.

## 0.9.15

- **A rare crash is fixed.** When a game with many mods and large models ran out of room in the game's memory, one kind of leftover block could be given back wrongly and crash the game later.
- **Pokemon XG:** with the Gen 5-7 pack, a Pokemon marked with a hidden ability now uses it on XG too. Wild Pokemon, shops and the Ability Patch work as before.
- **Ultra Sun / Moon Pokemon (converter 0.2.23):** the eyes of Fletchling's family, Scatterbug and Alolan Rattata are lit like the rest of the body. Make the Gen 5-7 pack again to see it.
- **Continue goes back to the same mod room** when installing another place changes its floor number. The people in the room keep their saved identities.
- **120 Hz screens and TVs:** at 60 fps and above, a late picture that catches up on the next field no longer counts toward the five-second switch back to 30 fps.
- **Pokemon Follow:** at most one follower helper runs in each room. Before, one that waited behind a battle or a menu could be started again and again until the game ran out of tasks.
- **The Pokedex shows the Pokemon's model picture** when you have one, and the game's own portrait otherwise.
- **Story mods can do more:** show up to 22 Pokemon in one room with models from any source, offer moves through the game's learning and forgetting menus, change a party member's form (Rotom's appliance and its move too), give sleep, freeze, poison, bad poison, burn or paralysis a set number of turns, rename Battle CDs, change both explanations and add lessons to the Battle Sim terminal. The modding guide describes each one.
- **Mod makers:** a new tool, `xd_mod_tidy`, checks a mod's JSON and Luau files with file, line and column and tidies the JSON (it keeps a backup). Mods can show a Pokemon picture and a custom ball icon in minigames.
- **The five original mods have new versions** (separate downloads, not part of this update): Battle Tower 1.4.0, Co-op: Player 2 1.3.0, More Player Models 1.5.0, Pokemon Follow 1.6.0 and Safari Zone 1.4.0. They need this version of the port. Highlights: world-map rides on the bike with the sidecar or the scooter, the Bodybuilder as a fifth hero with his own walk and run, Player 2 previews at New Game, more reactions when you talk to your following Pokemon, smoother steps, and a Safari Ball counter with a whistle when time is up.
- **Online: nothing changes for battles** (battle version 14 stays): a 0.9.15 game still battles 0.9.12, 0.9.13 and 0.9.14 games. Trades are not affected. The new timed statuses and Battle CD text only exist inside mods, and a room with mods already needs the same mods on both sides.

## 0.9.14

- **New setting "Slow-motion key"** (Settings > Gameplay, and the launcher's Gameplay tab; a key on the Controls page, the ` key at first, no controller button until you pick one): hold it and the whole game runs slower, at a quarter, a half or three quarters of normal speed ("Slow-motion speed"), and the sound is slowed down with it. The game itself plays out exactly the same, only slower, so it is good for watching a move animation closely. Off by default and in Original. It does nothing in online battles, while a battle replay plays, or while a recording is replayed; the fast-forward key wins if both are held. With the frame rate on 60 or more, the extra in-between pictures pause while the game is in slow motion.
- **New setting "Free camera without pause"** (Settings > Video and the launcher's Video tab, next to Photo mode; off by default and in Original): with Photo mode on, the photo key (F8 at first) no longer pauses the game but switches a free camera on while the game keeps playing; press the key again or Esc to end it. Look with the mouse (hold the right button) and move with W, A, S, D, Q and E; play with a controller meanwhile. Only the picture on your screen changes, the game does not notice the camera. It is not available in online battles, while a battle replay plays or while a recording is replayed (the photo key then pauses the game as before).
- **New setting "Full faint animation"** (Settings > Gameplay and the launcher's Gameplay tab; off by default and in Original): a Pokemon that faints plays its whole fainting animation before it goes back into its ball, instead of being called back part way through. The battle takes a little longer, and because the game's animations draw random numbers as they play, a battle with this on does not play out the same as one without it. Never used in online battles, battle replays or while a recording is replayed.
- **Crash fixed: bringing out a Pokemon while a foe is in the air** (the foe has used Bounce, Fly or the like and you open the party menu or send out a Pokemon): the game could crash. It no longer does. A mod's model that has no bump data no longer stops the game either.
- **Android: the game starts again on phones where it stopped at the very start** (a memory address of the sound code was cut in half, and the window library could find no free place for its memory).
- **Gen 5-7 pack (make it again to get it): Liquidation and Shadow Bone lower the target's Defense**, as in their games; and a Pokemon of the Gen 5-7 pack no longer inherits the egg moves of the Pokemon whose place it takes.
- **Gen 4 pack from your Battle Revolution disc (make it again to get it): Natu and Nincada have their eyes and head right** (flat-coloured parts were drawn too low and hidden).
- **More Shadow Pokemon: a Shadow Pokemon you snagged does not come back in the team of a story trainer you fight again.**
- **A room whose save would be too big no longer crashes the save**: the game saves without that room's part (you continue from the room's normal start, not the exact spot) and writes a line in the log. Normal saves are byte for byte as before.
- **The battle move camera's zoom can be set by the port** (nothing changes for you: the camera works out the same random numbers as before).
- **F10 (bug report) is back to how it was**: the note drawn over the game's picture ("Saving bug report..." and "Bug report saved: ...") is gone again. F10 still saves the report, and says so in the window's title bar as before. The reports are in the data folder's reports folder; the launcher's Reports page lists them.
- **"Speed up the opening" is gone again**: holding START only sped up the opening cutscene while you held the button, so it was not worth having. Use fast-forward (which the game already has) instead. If your saved settings still mention it, that is fine: it is simply ignored.
- **Online: nothing changes for battles** (battle version 14 stays): a 0.9.14 game still battles 0.9.12 and 0.9.13 games, and the battle works out exactly as before. The new settings above are switched off in online battles. One thing to know: if you make the Gen 5-7 pack again (for Liquidation and Shadow Bone), your pack differs from a friend's older pack, and the room then asks you both to have the same pack, as it always does.
- **Mods can say which rules they are made for** (`"needs_rules": ["gen4"]` in mod.json; also `xd`, `gen5`, `gen6`, `gen7`): if you switch such a mod on at New Game and choose other rules, the New Game screen shows a plain warning that the mod may not work as it should. It is only a warning: nothing is blocked. Mod makers: docs/modding/sharing.md.
- **For mod makers**: a mod's own mode can put its menu in the SAVE place, keep a picture for each run and its own screens (`mode_cover`), and keep each run's own rules and packs (`mode_rules`); a mode can own the trainer name and offer a look picker; field Pokemon: 16 at a time, with capacity and memory questions, release, and a guard when the room's memory is nearly full; a mod can play its own sound in a room, louder near a spot (`mod_sound_play`); a mod may add up to 256 person rows (was 32) and register up to 1024 story functions (was 64); optional sleep and wake faces for Pokemon a field mod shows; a mod's Shadow Pokemon show their own species on the Shadow Monitor; the Mac Graphics mode text is now a full sentence. See docs/modding/.

## 0.9.13

- **Mods: a mod's own mode with several rooms no longer pulls you back to its first room** (and could crash when you opened a menu right after): every room the mod adds now counts as inside its mode.
- **Tick pages ask before B throws your ticks away**: on a page where you tick several things (the move pick of a mode that lets you choose moves, for one), pressing B by accident used to close the page and lose everything you had ticked. Now, if you changed a tick, B asks "Keep these moves?" with two choices: **Keep choosing** (back to the page, all ticks still there) or **Cancel** (closes as before). If you changed nothing, B closes the page at once. Mod makers: this is on for every tick page (`mod_pick`) by default, with `confirm_cancel = false` to turn it off and `confirm_text` for the question's words (docs/modding/story-scripts.md).
- **The window that says a mod was refused can now be read in full**: when a mod you add from the Browse tab is refused (the safety scan or the checker found problems), the list of problems used to be cut off on the right and could not be selected. Now the long lines wrap, the box grows when you make the window bigger, you can select text in it and copy it, and there is a "Copy the report" button for the whole report. The window also says where the whole report is saved (a text file in the launcher's log folder) and has an "Open the folder" button. Same on Windows, Linux and Mac.
- **New setting "Glow in cutscenes"** (Settings > Video, and the launcher's Video tab): the soft, hazy glow the game lays over some cutscenes (the opening on the ship, for one) draws the picture again a few times, a little shifted, which makes lights and edges look doubled or tripled and tires some eyes. On is the game as it is (the default); off leaves the glow out. Only how it is drawn changes, nothing the story does.
- **New setting "Speed up the opening"** (Enhanced: on): hold START for a second in the opening cutscene on the ship (after the name entry) and it plays fast until you let go. The scene is not cut, so everything in it still happens in the same order and your save is the same. A line at the start of the scene says so.
- **F10 (bug report) now says what it did on the picture itself**: "Saving bug report..." and then "Bug report saved: report_...zip (in <folder>)" for 15 seconds, so it also shows in full screen and borderless (it only changed the window title before, which is not visible there). The reports are in the data folder's reports folder (normally %APPDATA%\Pokemon XD
eports; the launcher's Reports page lists them).
- **New setting "Graphics mode"** (launcher Settings and in-game Settings, Video): if the picture stutters or flickers on your graphics card, you can now try another way of drawing. **Automatic** (the default) works as before; on Windows you can also pick **DirectX 12**, **Vulkan** or **DirectX 11**, on Linux and Android **Vulkan** or **OpenGL ES**; a Mac always uses Metal, so there is nothing to choose there. It takes effect the next time the game starts. If the mode you chose does not work on your computer, the game tells you once, starts in Automatic and puts the setting back on Automatic. The log's start lines say which mode was asked for and which one runs.
- **Logs say more about stutter**: the log now has a "[hitch]" line whenever the game's pictures stand still for 0.4 s or more (how long, and whether the game was busy or only waiting), the minute line says when the sound card's own thread woke late, and the in-between pictures write why they were left out ("too dear", "PC too slow")
- **Frame rate 60: a few milliseconds of sound gap no longer drop you back to 30 for seconds** (a player on a 120 Hz TV: "60 shown, but unstable 30 fps and microstutter"): the in-between pictures were switched off for 5 to 10 seconds at every tiny sound hiccup (even 1 ms), and also at every start and end of fast-forward, loading and after a fast battle animation, so it was 30 a second right after almost every battle. They now only step aside when the sound really starves while they are being drawn (at least 3 gaps and 30 ms of lost sound within 10 seconds, or 100 ms at once), then for 2 seconds (longer only if it keeps happening, up to 30). The log now says every time why they were cut or left alone, and when they came back.
- **Sound: opening a menu no longer leaves the sound running behind the picture afterwards**: after a menu (the starter list, the settings page) the game's sound was counted as "the PC is too slow" and delayed by up to 0.3 s for a minute or two; a loading pause of more than a second no longer does that either
- **Long Pokemon trail behind you**: a long follower (Ekans, Arbok, Onix, Steelix, Gyarados, Dragonair, Seviper, Rayquaza and the like) is now drawn along your own footsteps, its whole body behind you and its tail following the way you went, instead of sitting on top of you or curling round you. Other followers are unchanged.
- **Mods: ★ ☆ ♥ ● show in the game's own message windows** (a mod's "You have ♥15 to spend" showed a white box). The port makes these four letters for the game's fonts at start-up, so any mod text in a message window, list or page can use them on every system.
- **Mods: new rules for a mode's own script**: `exp_rules{team_exp_share=true}` (the whole team shares experience with every rule set while the mode runs), `exp_rules{friendship_gain=n}` (friendship grows n times as fast), `evolution_items(species)` and `evolves_by_friendship(species)` (what a Pokémon needs to evolve in the run's rules, Mega Stones included), and `give_party_pokemon{friendship=n}`. The story game never changes.
- **Exp. Share for the whole team is a switch you can use**: the Gen 6 and Gen 7 rule sets give the whole team a share of the experience, like the real games, and a player found it switched on by itself. The setting "Exp. Share for the whole team" (Settings, and the launcher's settings) now has three choices: **Automatic** (the default: on with the Gen 6 and Gen 7 rules, off with the others), **On** (with every rule set) and **Off** (never). It works from the end of the next battle; the Original rule set and the Gen 3-5 rules play exactly as before in Automatic. The New Game screen says so when you pick Gen 6 or Gen 7. It is a new setting, so an old saved on/off value is not used.
- **Mods: people and chests a mod adds to a room are there right after CONTINUE** (they used to appear only after you left the room and came back, because the game set the room up, then removed everyone the save did not list). A mod no longer needs a workaround for it; people the save did list are not doubled.
- **Android: making the Gen 5-7 pack no longer gets stuck on form pictures**: a picture that crashes the drawing helper is remembered (also after Stop or a restart) and skipped, so the pack always finishes; a form without its own picture keeps its species' picture, and the notification says how many. Stop no longer shows 648/648. Keep the app open with the screen on while it draws.
- **Launcher: a mod's Make row shows even while another make runs** (it used to be missing until, for example, the HD models were done); it waits with a plain line instead.
- **Launcher: "Start a new save" for a mod's own mode** (Save page): the old save is moved into the save backups, never deleted.
- **A story save no longer lists a mod that only adds its own mode** on the launcher and in the game.
- **Pokemon XG: the Gen 4-7 rule sets are greyed out on the New Game screen** (XG has its own modern rules; before, they could be picked and did nothing), and Fairy is not offered there.
- **For mod makers**: flowing water on your own room pieces (`"scroll"` on a glTF piece's material); `button_label("A")` tells a mod the player's real button (device, name, picture), with a notice when the player switches controller, and `mg_button` draws the port's own button picture in a minigame; `xd_data_mods --text` also lists every room's own texts (with the room's name).

## 0.9.12

- **Ultra Sun / Ultra Moon models: Primal Kyogre's fins and body are solid (make the models again to get it)**: the patterned windows on Primal Kyogre's fins, head and body showed the arena wall behind them. Now the glowing red, yellow and teal patterns sit on a solid body, as in the real model. Torracat's bell now shows the little clapper inside it. Press Make on the Gen 5-7 pack to get it; no other Pokemon looks different.
- **Gen 4-7 rules: Struggle, Roar and Whirlwind could never hit; fixed.** (They are meant to never miss; the number written for that made every attempt miss.)
- **Gen 4, 5, 6 and 7 rule sets: many more battle rules now match the real games** (the Original rule set is unchanged, move for move). Moves: Struggle's recoil is a quarter of the user's own HP; spread moves (Rock Slide, Earthquake, Surf ...) do three quarters of their damage when they hit two Pokemon; Surf also hits your partner; Waterfall can make the foe flinch; Acid lowers Sp. Def; Explosion and Self-Destruct no longer halve the target's Defense from Gen 5; Tailwind lasts four turns from Gen 5; Knock Off hits harder against a held item from Gen 6; Facade is not weakened by a burn from Gen 6; Recover has 10 PP; Mind Reader, Lock-On, Foresight, Odor Sleuth, Bide and Struggle can no longer miss; Roar and Whirlwind never miss and go through Protect from Gen 6; Bide goes first; Water Shuriken is a physical move in Gen 6; a few moves are contact moves (or stop being) and can be copied by Magic Coat, Snatch or Mirror Move as in their generation.
- **Abilities and items**: Static, Flame Body, Poison Point and Cute Charm trigger 30 % of the time and Effect Spore 30 % from Gen 4; Rough Skin takes an eighth of the attacker's HP in Gen 4 and 7, a sixteenth in Gen 5 and 6; Sturdy also keeps the holder at 1 HP from full HP (Gen 5 on); Pixilate, Aerilate and Refrigerate boost by 30 % in Gen 6; Gale Wings works at any HP in Gen 6; Prankster's status moves fail against Dark Pokemon in Gen 7; Weak Armor raises Speed by one stage (not two) and Iron Barbs hurts for a sixteenth in Gen 5 and 6; Parental Bond's second hit is half as strong in Gen 6; Normalize boosts its moves by 20 % in Gen 7; Light Ball also doubles Pikachu's Attack; type-boosting items (Charcoal, Mystic Water ...) give +20 % and the Sitrus Berry heals a quarter of the HP.
- **Gen 4, 5, 6 and 7 rule sets, second round** (the Original rule set is unchanged): Growth also raises Attack from Gen 5 (twice as much in sun); Minimize raises evasion by two and Tail Glow Sp. Atk by three from Gen 5; String Shot and Sweet Scent lower by two from Gen 6; Volt Tackle can paralyse (Gen 4 on); Protect, Detect and Endure used again and again fail by thirds, not halves (Gen 5 on); binding moves (Wrap, Fire Spin ...) hurt an eighth each turn and last 4 or 5 turns (Gen 6 on); Toxic from a Poison Pokemon never misses and sound moves go through a Substitute (Gen 6 on); Volt Absorb takes Thunder Wave (Gen 4 on); Stench makes the foe flinch one time in ten (Gen 5 on); Overcoat does not stop powder moves in Gen 5; Fell Stinger gives +2 Attack in Gen 6; in Gen 7 the Figy-type berries are eaten at a quarter of the HP and heal half, and Soul Dew gives Latias and Latios stronger Dragon and Psychic moves instead of more Sp. Atk and Sp. Def. Also: the Exp. Share for the whole team is on in Gen 6 and 7, the Poke Ball shakes use the later games' formula in Gen 6 and 7, and each generation has its own EV yields. Light Ball and Normalize are now worked into the damage formula itself, not scaled afterwards.
- Still as in XD: Future Sight and Doom Desire work out their damage when used (a request for the decomp is written), Facade's burn rule and the spread-move damage can be one HP off, the new battle items of later games (Gems, weather rocks, Light Clay and so on), most small ability differences between generations, base experience and friendship per generation.
- **Gen 4: the sandstorm raises the Sp. Def of Rock Pokemon** (it started in Gen 5 here; the real Gen 4 games already had it).
- **The launcher updates only the models that changed**: when a new version only changes a few Ultra Sun / Ultra Moon or Battle Revolution models, the Extra assets page offers "Update N models (about M minutes)" and makes just those again, instead of the whole pack (the Gen 5-7 pack takes over an hour). "Make everything again" stays next to it. This update itself changes the cries, so the first time you do need the full make for the Gen 5-7 pack (see the cries line below); after that, small changes are quick.
- **Porygon-Z has its eyes** in the Gen 4 pack made from your Battle Revolution disc (make the Gen 4 pack again to get it; only Porygon-Z is drawn again).
- **Gen 5, 6 and 7 move priorities are right**: Fake Out goes first with +3, Protect, Detect and Endure +4, Extreme Speed +2, and the other moves that go early or late as in their games. Only the Gen 4-7 rule sets are affected; the Original rule set is unchanged.
- **Gen 5-7 cries**: Woobat, Blitzle, Swoobat, Reuniclus, Joltik, Drapion and 7 more Gen 4-5 Pokemon had another Pokemon's cry (Woobat used Mew's). They now have their own. Make the Gen 5-7 pack again to get it.
- **Rowlet's head is round again** (Gen 5-7 pack): since 0.9.8 a Pokemon with a second body that only shows in some moves (Rowlet's open wings) had its normal body slimmed too hard, so it looked lumpy. Make the Gen 5-7 pack again to get it.
- **Walking Pokemon keep their walk**: some big Ultra Sun / Ultra Moon and Battle Revolution models (Arcanine, Kangaskhan, Ninetales and others) lost their walk and run to make room in the file; now they keep them. Pokemon with no legs move their own way: snakes and worms slither, balls and boulders roll, floating Pokemon glide. Make the packs again to get it (the launcher tells you when).
- **With the Pokemon Follow mod: a Pokemon put away just as you go through a door no longer gets stuck** half put away in the next room.
- **A mod's own mode now uses the newest rules your packs allow** (it played with the Gen 3 rules since 0.9.11), starts without a detour through another place first, and a Shadow Pokemon there lists its Shadow moves first, as in the game.
- **A sound effect that buzzed is fixed** (the sound player waited wrongly for a note to end; it is part of the game's updated source).
- **The stream overlay's moving-picture helper stays out of the way**: it runs at the lowest priority so it does not slow the game, and gives up for the session after two runs that make no picture.
- **For mod makers**: a room change that only adds a door now counts as a place mod; a mod can add its own people (their own rows in the people table); a mod can have its own minigame screen, entered like Battle Bingo; and the people of the rooms no longer get mixed up when a mod adds a room. See docs/modding (rooms, change-data, minigames).
- **For mod makers, also**: a mod's message texts can be longer than the game's own (the Battle Sim's training programs too); a stat-change block can show its own line instead of the game's "rose / fell" line (`"message_replaces": true`); a mod can change a foe's team just before a battle, change how people and Pokemon look and give a model another model's hair; story scripts can empty the bag (`bag_clear`), set the money (`set_money`) and give a Pokemon's moves their PP; a single battle can be made a double battle, and the teams of the opening Battle Sim can be changed. See docs/modding.
- **Mods that add moves or Pokemon work with the Gen 4 and Gen 5-7 packs**: a mod's new moves took the numbers the packs' moves use, so every Pokemon's level-up moves were wrong (often the mod's own move). Now the mod's rows come after the packs'. If you played with such a mod and the packs, start a new game. The mod checker no longer calls a pack's move "not found".
- **Mods together can add up to 256 new trainers** (it was 64, too few for several story mods at once).
- **A mod that only adds its own mode stays out of the story**: it is no longer loaded into a story New Game or Continue, only into its own mode (VS MODE). A mod with a mode and story content says `"also_in_story": true` in mod.json.
- **Android: starting a mod's own mode from VS MODE works** (the restart forgot it was the mode and began a normal New Game).
- **For mod makers: pictures from your own disc in a minigame**: a mod's make script can list an archive's pictures (`texture.list`, make interface 5) and write them into the mod's own folder when the mod is added, and the minigame screen draws them like the mod's own pictures (for example the Pokemon faces). Nothing from the disc goes in the shared mod.
- **Online: a 0.9.12 game only battles another 0.9.12 game** (battle version 14), because the Gen 4-7 rules and the move priorities now work out differently. An older game is refused with a message that the other player needs the same game version. Trades are not affected.
- Still as in XD, waiting for the decomp: how long sleep, confusion, Taunt, Encore and Disable last, the confusion self-hit chance, the experience formula and Hidden Power's power (the request is written). Online rooms played with these rule sets need both players on this version.

## 0.9.11

- **A fix for mods that add their own mode (it starts straight in its own room)**: choosing a mod's own mode on the title's VS MODE page now goes straight into the mode's room. The New Game setup screen and the Faithful / Enhanced question are skipped, and an empty card file no longer counts as a save, so there is no "does not contain Story Mode saved data" message any more.
- **Android: making the Ultra Sun / Ultra Moon models uses the app's own lists**: the model packs are always made from the lists that come with the app, never from an old copy left on the phone. This fixes the message "a table is missing the key port_code".
- **Online: a 0.9.11 game still battles 0.9.10, 0.9.9 and 0.9.8 games** (battle version 13 stays): battles work out exactly as before, so you do not have to update together. Trades are not affected.

## 0.9.10

- **Ultra Sun / Ultra Moon models: flames look like flames (make the models again to get it)**: the fire on Alolan Marowak's bone and head, and the flames of Mega Charizard X, Mega Charizard Y and Mega Blaziken, were drawn as big flat orange sheets. They now keep the flame's own shape, are see-through at the edges, run from yellow at the foot to red at the tip, and flicker. Primal Kyogre's glowing red and yellow patches under its body are yellow and red, not plain white. (If Primal Kyogre looked half see-through and pale in your game, your models were made by a converter older than 0.2.13: the launcher's Make button makes them again.)
- **Ultra Sun / Ultra Moon models: Primal Kyogre's fins and body are solid (make the models again to get it)**: the patterned windows on Primal Kyogre's fins, head and body showed the arena wall behind them. Now the glowing red, yellow and teal patterns sit on a solid body, as in the real model. Torracat's bell now shows the little clapper inside it. Press Make on the Gen 5-7 pack to get it; no other Pokemon looks different.
- **Online: a 0.9.10 game still battles 0.9.9 and 0.9.8 games** (battle version 13 stays): battles work out exactly as before, so you do not have to update together. Trades are not affected.

**For mod makers:**

- **A fix for mods that add their own mode**: a mod that gives the title's VS MODE page a row of its own (a mode with its own save) now shows that row on every story save, also one that was started without the mod; before, the row only showed on a story started with the mod switched on. The mod writes its rows in `mod.json` ("modes") and is still only loaded when its mode starts, so the player's story save is not touched. [Details](modding/story-scripts.md).

## 0.9.9

- **Nothing changes in how the game plays**: this update brings new tools for mod makers and the next steps of the decompilation. All of the new tools are off unless a mod uses them: without such a mod the game plays exactly like 0.9.8, and your saves and settings are not touched.
- **More of the original game's code**: another 52 functions of the game are now matched to the original game's own code and the port builds from them (the port's build uses a newer snapshot of that work). You should not see a difference; every check of the game passed with it.
- **Online: a 0.9.9 game still battles 0.9.8 games** (battle version 13 stays): battles work out exactly as in 0.9.8, so you do not have to update together. Trades are not affected.

**For mod makers:**

- **A mode of your own**: a mod can add a row to the title menu's VS MODE page (next to ONLINE BATTLE when that is offered) that starts a mode with a save of its own, in a room of the mod, and a field-menu entry to leave it. The player's story save is never touched. [Details](modding/story-scripts.md).
- **A mod's own storage**: a script mod can keep records (whole numbers and short texts) in collections of its own; they go into the save and come back after CONTINUE. [Details](modding/save-extension.md).
- **Party, PC box and bag**: a script can swap Pokemon between the party and a PC box, put a whole party or bag away and bring it back, open the game's own PC box as a chooser, and learn when a Pokemon was caught and where it went.
- **Shadow Pokemon of your own**: a mod can fill the disc's empty Shadow rows, make a foe's Pokemon a Shadow Pokemon (with its catch rate), give a Pokemon made to measure (also shiny), and purify a Pokemon from a script. [Details](modding/change-data.md).
- **Menu and picture helpers**: pages, picks and shops in the game's own windows, a shop that sells for the player's own money, stars and hearts in texts, a small box in the corner of the screen, and your own experience rules. [Details](modding/story-scripts.md).

**Optional mods** (separate downloads, not part of this update): none changed.

## 0.9.8

- **Fix: three rules did nothing in 0.9.7**: the "No items in battle" challenge, the Nuzlocke rule of one catch per area (a Poke Ball was not refused after the first catch) and the cheat that lets you catch a trainer's Pokemon had no effect in 0.9.7. They work again, as in 0.9.6. Saves and settings are not touched.
- **Every Gen 4 to 7 move works now** (with the Gen 4 pack and the Gen 5-7 pack): 206 of the Gen 5-7 pack's moves do what they do in the games. New this time: Bestow, Power Split, Guard Split, Simple Beam, Entrainment, Clear Smog, Incinerate, Echoed Voice, Techno Blast (takes the type of Genesect's Drive), Celebrate, Magnetic Flux, Gear Up, Laser Focus, Autotomize, Shore Up, Floral Healing, Strength Sap, Burn Up, Sparkling Aria, Smack Down, Thousand Arrows, Telekinesis, Final Gambit, Happy Hour, Wide Guard, Quick Guard, Crafty Shield, Mat Block, Wonder Room, Magic Room, Topsy-Turvy, Reflect Type, Electrify, Ion Deluge, Powder, Instruct, Speed Swap, Fusion Flare, Fusion Bolt, Retaliate, Stomping Tantrum, Belch, Throat Chop, Revelation Dance, Spectral Thief, Synchronoise, Moongeist Beam, Sunsteel Strike, Core Enforcer, Phantom Force, Hyperspace Hole, Fairy Lock, and Fling with a power and an effect for the usual items. Moves that hit a Minimized foe for double, the guard moves' wording and Beak Blast's "started heating up" message are in too. Celebrate says "Congratulations" with the trainer's name. All new messages are in English, French, German, Italian, Spanish and Japanese. [Status of every move](GEN57_MOVES_STATUS.md).
- **Double battles: the moves that need a partner work**: After You and Quash change who moves next, Spotlight draws the foes' single-target moves, Hold Hands and Aromatic Mist can be aimed at your partner, Pollen Puff heals your partner instead of hitting it, Floral Healing heals a partner too, and Shell Trap only counts a hit from a foe. The three Pledge moves combine when partners use two different ones in one turn: a sea of fire hurts the foes, a rainbow doubles your extra-effect chances, a swamp cuts the foes' Speed, each for four turns. In single battles these moves fail or hit plainly, as in the games. **Ally Switch still fails**: the game cannot swap two Pokemon's places. Z-moves are not in this version (planned for 0.10.0).
- **Every Gen 4 to 7 ability works now** (149 abilities, and the ones that help a partner in double battles). New or fixed this time: Contrary turns round plain stat moves too (Swords Dance lowers Attack), Big Pecks stops plain stat drops such as Screech, Defiant and Competitive answer right after a stat really fell (and also to the game's own Intimidate), Overcoat, Sand Force, Sand Rush, Ice Body and Snow Cloak take no weather damage they should not take, Long Reach moves no longer set off Rough Skin, Static and the other contact abilities, Analytic works when the Pokemon moves last, Komala's Comatose counts as asleep, Minior's Meteor form takes no status problems, Soul-Heart reacts to every faint, Parental Bond really hits twice, Battle Bond's Ash-Greninja throws its Water Shuriken three times, every Dancer copies a dance move (the fastest first), Infiltrator gets its status moves past a Substitute, and Imposter plays the Transform picture. In double battles Friend Guard, Battery, Telepathy, Victory Star, Sweet Veil, Healer, Receiver, Power of Alchemy, Aroma Veil, Flower Veil and Symbiosis work on the partner. Still missing: a model of its own for Zygarde's Complete Forme. [Status of every ability](GEN57_ABILITIES.md).
- **A mod you add is not undone by the Gen 4 to 7 rules or the randomizer any more**: with the rule set's numbers on (Enhanced XD with Gen 4+ rules), the rules were applied after your mods and rewrote the abilities (and stats and types) a mod had set, so a mod's new ability on Milotic or Gyarados never ran. Now your mods come after every built-in rule and option, the randomizer included, and win where they set the same number. The log says so; with the randomizer, the spoiler log and the New Game page say to share your mods together with the code. A mod can also change a Pokemon that the Gen 4 / Gen 5-7 packs add.
- **A newer version of a place mod you have on is taken quietly**: Continue no longer says "carries on without it" when the place mod only got an update.
- **Ultra Sun / Ultra Moon models, limbs and wings (make the models again to get it)**: an arm or leg no longer twitches or spins for a moment (Meditite's arm, Gabite's limbs; their walk too, which looked like not walking), a bird's second, folded wing no longer stays on screen beside the flapping one (Pidgey, Pidgeot, Spearow ...), and meshes a move switches on and off, such as Torchic's mouth, follow the move. The launcher tells you when your Ultra Sun / Ultra Moon models were made by an older version.
- **Online: a 0.9.8 game only battles another 0.9.8 game** (battle version 13), because moves and abilities now work out differently. An older game is refused with a message that the other player needs the same game version. Trades are not affected.

**For mod makers:**

- **Make interface 3**: a mod's make script can put whole new functions in the place of a disc script's own (a `replace` section in a plan, with the new `store` and `jnz` lines). Use `"make_api": 3`; mods written for 1 or 2 come out exactly as before. See docs/modding/building-from-the-disc.md.
- **Change the abilities the game already has**: give one of the game's own abilities (ids 1-123, and the Gen 4 pack's) new effects with `"override": true`, without using up one of the few free ability numbers. The game's own effect is switched off, or kept with `"keep_native": true`; a new description line is possible too. [Details](modding/battle-effects.md#changing-an-ability-the-game-already-has-098).
- **Two Pokemon in one message**: in a battle effect's "message", `{user}` is the Pokemon whose ability or move it is, and `{target}` (the same as `{name}`) is the Pokemon the effect acted on, so an Intimidate-like ability can say "{user}'s Quell cut {target}'s Sp. Atk!". A made-up word in braces is now listed as a problem by the mod checker. [Details](modding/battle-effects.md).
- **hidden_abilities** in a battle file can name an ability that a mod defines (by the mod's name). [Details](modding/change-data.md#when-two-mods-change-the-same-thing).

**Optional mods** (separate downloads, not part of this update): **More Player Models 1.4.3** (needs 0.9.8): Wes, Brendan, Rui and May no longer stand in a T-pose in the visor look that the story switches to after the Snag Machine is stolen; remake the heroes from the Extra assets page. Pokemon Follow, Co-op: Player 2, Battle Tower and Safari Zone did not change.

## 0.9.7

- **Held battle items at Mt. Battle**: with Enhanced XD, the Gen 4 pack and the Gen 4 to 7 rules, the Mt. Battle prize desk has a new page of held items for battle, each 6,000 Poke Coupons. As in the later games, you get the items from the generation of your rules: Gen 4 rules sell and use 12 (Life Orb, Toxic Orb, Flame Orb, Choice Scarf, Choice Specs, Wide Lens, Zoom Lens, Focus Sash, Expert Belt, Black Sludge, Muscle Band, Wise Glasses), Gen 5 rules add Eviolite, Rocky Helmet and Air Balloon, and Gen 6 and 7 rules add Assault Vest and Weakness Policy. An item from a later generation does nothing in battle. With Gen 5 rules and later, a used-up Focus Sash, Air Balloon or Weakness Policy comes back to its holder when the battle ends; with Gen 4 rules it is gone for good. Enhanced XG adds Wide Lens, Muscle Band and Wise Glasses at their normal prices. Original keeps its old prizes.
- **Mods can give a Pokemon its hidden ability**: a battle CD or trainer mod can now say that one particular Pokemon has its species' hidden ability. [How to do it](modding/battle-effects.md#give-one-trainer-or-battle-cd-pokémon-its-hidden-ability-097).
- **Online battles: a 0.9.7 game only battles another 0.9.7 game**, so older games can't work out different results (for example for weather or abilities) from the same turn.
- **Mods can change an ability the game already has**: a mod can now replace one of the abilities that come with the game by giving the same ability number again, and a mod that only hands out hidden abilities is no longer skipped. [Details](modding/battle-effects.md).
- **Defiant and Competitive now work against a mod's ability that lowers a stat** (an Intimidate-like ability from a mod). They react only when the other side's Pokemon lowers the stat: not for your own Pokemon's drop, not when the drop was blocked (Clear Body and so on) or the stat could not go lower, and not when Contrary turns the drop into a rise.
- **Held item messages use their own words**: Rocky Helmet says "... was hurt by the Rocky Helmet!", Black Sludge says "... was hurt by its Black Sludge!" (before, both used Life Orb's words), and a Pokemon holding an Air Balloon says "... floats in the air with its Air Balloon!" when it comes in. In every language the game has.
- **Heavy Metal and Light Metal now also count against Low Kick and Grass Knot** (a heavier or lighter target), not only for Heavy Slam and Heat Crash, and Mold Breaker, Teravolt and Turboblaze ignore them for Low Kick and Grass Knot too, as for every other move.
- **Turboblaze and Teravolt announce themselves** when Reshiram, Zekrom or Kyurem comes in ("... is radiating a blazing aura!" / "... a bursting aura!"), as in the later games, in every language the game has. Their effect (the foe's ability is ignored, as Mold Breaker does) was already there.
- **Alolan forms and other forms have their own hidden abilities** (a tester, Gen 7 rules: the save editor offered Alolan Vulpix only Snow Cloak). Alolan Vulpix and Ninetales: Snow Warning, Alolan Sandshrew and Sandslash: Slush Rush, Midnight Lycanroc: No Guard and so on, read from your pack's own form records; forms that have none (Megas, Rotom's forms, Dusk Lycanroc, Alolan Raichu) still have none. Nothing to make again.
- **Midnight and Dusk Lycanroc**: Rockruff evolves at level 25 or more, as before, into Midday Lycanroc. Now it can also become the other two: give it a Sun Stone to hold for Midday, a Moon Stone for Midnight Lycanroc or a Dusk Stone for Dusk Lycanroc, and the stone is used up when it evolves. A Rockruff below level 25 holding a stone does not evolve yet. The game's clock is not used. (Needs the Gen 5-7 pack and Gen 4 pack; the Mt. Battle prize desk sells the stones.)

## 0.9.6

- **Fix: crash right after Jovi joins with Pokemon Follow** (a tester, Kaminko's house: "the game locked up and closed" as you start walking with her): your walking Pokemon borrowed Jovi's figure for its hidden place, and when Jovi joined, giving that place its own figure back also threw away the file Jovi herself was drawn and animated from. The game could then close at once or a little later. The file is now kept while anyone in the room still uses it. No mod update needed.
- **Fix: the flames of Chimchar, Monferno and Infernape were missing (Battle Revolution models)**: in a Gen 4 pack made from Battle Revolution, Chimchar and Monferno had no flame at all and Infernape's head flame was a black spike. They now burn with XD's own flame, the one Charmander, Charmeleon and Charizard carry on their tails, and Infernape's head flame has its red and yellow colours. The same fault took the flames and clouds off some of XD's own Pokemon when they use the Battle Revolution looks (Charmander, Charmeleon, Charizard, Magmar, Moltres, Articuno's sparkles, Koffing's and Weezing's gas, Gastly's haze, Vaporeon, Magcargo, Torkoal's smoke): they are back. Make the models once more on the launcher's Extra assets page (the Battle Revolution models and a Gen 4 pack made from Battle Revolution both say "out of date"; one Make fixes both). A Gen 4 pack made from Ultra Sun / Ultra Moon already had the flames.
- **Pokemon Follow: the walking Pokemon no longer suddenly shrinks**: a big follower (Arcanine in Phenac City's plaza, after going through a door) dropped to about half its size next to a low edge and took seconds to grow back. It now only gets smaller for a wall that stays behind it for a second, only as much as it needs to fit, and smoothly; in really tight passages it still fits itself in.
- **Fix: assigning a controller button in the launcher also pressed it** (a tester, wireless GameCube controller): on the launcher's Controls page, after "Change", the button you pressed to assign was also taken as a launcher button (Z jumped to the next page, the triggers changed tabs, the launcher switched to its bigger controller layout). While "Change" waits, the controller and the keyboard now only assign; nothing else happens until you let go.
- **Co-op: who chooses in a battle**: with Player 2 on, controller 1 always chooses for the first (left) Pokemon and controller 2 for the second (right) one in a double battle, whoever started the battle; a single battle is chosen with controller 1. Until now a battle Player 2 started by talking to a trainer was chosen with controller 2 (in a double battle for both Pokemon), and a double battle needed a separate battle script to give controller 2 a Pokemon. The talk's text windows outside the battle still answer the controller of whoever started the talk. Needs this version of the game; Co-op: Player 2 1.2.2's Read me explains it.
- **Fix: Co-op: the camera jumped back and forth when a door opened** (a tester): a sliding door stops the walk for a moment while it opens, and the camera jumped from its co-op aim to Player 1 and back. It now stays put while the door opens and always moves smoothly.
- **Fix: Co-op: Player 2 showed another girl for a moment in every new room** (a tester): each new room faded in with the room's own figure for Player 2's place and only then turned into the look you chose. The chosen look is now there before the room is shown.
- **Co-op: Player 2's look "Lab assistant" is now called "Jovi", and the MODS page says where to pick it**: it is Jovi's figure; saved games keep the look. Player 2's look is picked on the New Game setup screen (EXTRAS, then Mods); the title screen's MODS page can change it once the game has been saved, and before that it now says where it is picked. Co-op: Player 2 1.2.2 (texts only).
- **Primordial Sea, Desolate Land and Delta Stream work as in the later games** (a tester asked; Gen 5-7 Pokemon: Primal Kyogre, Primal Groudon, Mega Rayquaza). Primal Kyogre's heavy rain makes damaging Fire moves fizzle out, Primal Groudon's extremely harsh sunlight makes damaging Water moves evaporate, and both keep every rain / sun effect. Until now they were ordinary rain / sun that stopped after five turns and that any weather move or ability could replace. Now no other weather can start while one of them is on; only the other two replace it, and it ends as soon as no Pokemon with that ability is left on the field. Mega Rayquaza's strong winds take away the Flying type's weaknesses the way the later games do. Their messages are in every language the game has. Your existing Gen 5-7 pack is read the new way when the game starts: nothing to make again. XD's own Pokemon and the plain game are unchanged.

## 0.9.5

- **Fix: Battle Revolution models skipped parts of their attacks and faints** (a tester: Arcanine, Vaporeon, Armaldo): the converter read Battle Revolution's animation keys one key late, so a body held a pose and then jumped to the next one; a fainted Armaldo even got back up and fell again. The animations now move smoothly. Make the models once more on the launcher's Extra assets page: the Battle Revolution models and a Gen 4 pack made from Battle Revolution now say "out of date", and one Make fixes both (until then they work as before). The game itself is unchanged.
- **Fix: Co-op: the controllers swapped after Player 2 went through a door**: when Player 2 walked into a door or room exit (or talked to someone who took you to another room), controller 1 steered Player 2 and controller 2 the hero from then on. Now each controller keeps its own player after every room change. No mod update needed.
- **Update a mod from the Installed tab**: when the store has a newer version of a mod you have, the Mods page's Installed tab now has an "Update" button right under the "Update on ..." note, so you no longer have to find the mod on the Browse tab. It works the same way (checked download, the old version kept for "Roll back", what your PC made for the mod kept).
- **Android: the Browse tab for mods** (a tester asked where the Safari Zone is): the phone launcher's Mods page now has the Browse tab the PC has, so mods such as the Safari Zone and the Battle Tower can be found, read about and installed on the phone, with no PC and no zip to move. The list, pictures and downloads go through the phone's own secure connection and are checked exactly as on a PC; each download has its own Cancel. A mod that builds its pieces from your disc (the Safari Zone, the Battle Tower) is made right after it is installed. "Look for updates at start" and the Installed tab's "Update" button work on the phone too. Upright, a mod's picture sits above its details.
- **Fix: Android: the app could close right after a mod was made from your disc** (the Safari Zone, the Battle Tower): making such a mod takes under a second on a phone, and ending its progress notification that quickly made Android stop the whole app. The notification now ends safely however short the work was. This also covers mods added with "Add a mod (.zip)".

## 0.9.4

- **Fix: purified Shadow Pokemon can be traded online**: every purified Shadow Pokemon was refused at the trade ("a Shadow Pokemon that is not purified"). Purified ones from More Shadow Pokemon past the game's own 128 can now be traded at the Pokemon Center PC too. Both players need 0.9.4: an older game still refuses them.
- **Shiny Shadow Pokemon in trades**: with the New Game option "Shadow Pokemon can be shiny", a shiny Shadow Pokemon can be traded once it is purified (it was refused as "Shadow Pokemon can't be shiny"). Not purified, it still can't leave your game. A save that plays the original game doesn't take one. Both players need 0.9.4.
- **More Shadow Pokemon in online battles**: the extra Shadow Pokemon of More Shadow Pokemon (past the game's own 128) can battle online once they are purified; they battle as the ordinary Pokemon they are now. Not purified, they still can't.
- **Fix: a possible crash with the walking Pokemon** when leaving a room (a tester's crash leaving Kaminko's manor): the walking Pokemon no longer touches a model that went away with the room.
- **Fix: taking a Pokemon out of a mod** (launcher Save page): every Pokemon was refused as unreadable since 0.7.3; the plain game's check reads them again.
- **Fix: stuck while changing keyboard keys with a controller**: on the in-game SETTINGS page (CONTROLS, Keyboard keys, also Player 2's), choosing a row waits for a key; until now only Esc on the keyboard got you out, so with a controller in your hands the game seemed frozen. B or START on the controller now keeps the old key too, and the message says so.
- **Fix: Co-op: Player 2 together with Pokemon Follow**: after opening and closing the party menu, Player 2 no longer turns into the lab's little girl (the look you chose comes back after every room change and menu), and the Pokemon Follow Pokemon now walks behind you both instead of taking Player 2's place. No mod update needed.
- **Fix: Disarming Voice always missed** (Gen 5-7 Pokemon): it now never misses, as in the later games. The same was true of Clear Smog, Hyperspace Hole and Hyperspace Fury. Your existing Gen 5-7 pack is corrected when the game starts: nothing to make again.
- **Fix: Storm Drain and Lightning Rod with the Gen 5, 6 or 7 rules**: a Water move (Storm Drain) or an Electric move (Lightning Rod, Thunder Wave included) now does nothing to the Pokemon and raises its Sp. Atk, as from Black / White on. With XD's own rules and the Gen 4 rules they still only draw the move in a double battle, as in Ruby / Sapphire and Diamond / Pearl.

## 0.9.3

- **Mod updates for mods you installed yourself**: the launcher's mod browser (Mods page, Browse) now recognises a mod however you installed it (unzipped by hand, a Thunderstore mod manager, an older launcher) and says "Installed (up to date)", "Update available", "Update needs port X" or "Installed (newer than the store)". "Update" replaces it in its own folder; the old version is kept for "Roll back", and what your PC made for it from your discs is kept. A download that turns out to be a different mod with a similar name is added beside yours instead of replacing it.
- **Check for mod updates when the launcher starts?** Asked once (Yes / Not now / Never) when you have mods. With yes, the launcher looks at the store's mod list once per start and the Mods page says "N mod updates available". It never downloads or installs anything by itself; nothing goes online before you say yes.
- **Our mods on Pokemon XG**: the Battle Tower, the Safari Zone and More Player Models now work on Pokemon XG too (the romhack the port also plays), built from your plain XD disc as on XD; Pokemon Follow and Co-op: Player 2 already worked and now say so. Update the mods (Battle Tower 1.3.0, Safari Zone 1.3.0, More Player Models 1.4.2, Pokemon Follow 1.5.1, Co-op 1.2.1) from the launcher's Mods page.
- **On XG, a move named in a mod is the real one**: XG has two moves called Protect (and Calm Mind, Curse, Dragon Dance and a few more), one of them a 1-PP copy; mods naming the move now get the real one (the Battle Tower's trainers had a Protect with 1 PP). Nothing changes on Pokemon XD.
- **Safari Zone on XG**: the battle text says "threw the SAFARI BALL" instead of XG's "Shady Ball".
- **Fix: Co-op: Player 2 without a second controller**: playing alone with the co-op mod on no longer leaves you stuck next to Player 2 (the game looked frozen in the lab after the first battle). Without controller 2, Player 2 now walks behind you; with controller 2 nothing changes.
- **Android: newer Snapdragon phones**: 3D models drawn as spikes on phones with an Adreno 8xx graphics chip (Adreno 829, 840) should be fixed: those chips use the safer way of reading models again. Please tell us if it still happens.

## 0.9.2

- **Fix: a crash with the walking Pokemon** (the Lead follows mod): the game no longer crashes when you leave a room while fast-forward is held.
- **Walking Pokemon sizes**: flat and long Pokemon (Vibrava, Yanma, Mantine, Wingull, Seel, Stunfisk, eels, fish...) are sized by their length as followers instead of looking far too big. A follower made smaller near a wall no longer grows back every time you turn.
- **Walking Pokemon shadow**: the walking Pokemon casts a shadow on the ground like the game's people.
- **Fix: a person missing from a room**: the walking Pokemon no longer takes the place of a person of the room (Jovi was invisible in Kaminko's house); it walks in a free place.
- **Fix: language packs**: with a European language pack (German, French...), the arrow at the end of a message shows again instead of a tiny squashed copy of the whole message after a battle. Battle Bingo arrows, P*DA faces and a battle label use the right pictures too.
- **New Game: "As last time"** really remembers your last New Game setup between starts (rules, Pokemon, challenges, looks, extras, PC boxes, timer). A randomizer or More Shadow Pokemon setup comes back with a new random seed (type the old code to play the same game again), and a mod you switched on in the mod list since then is offered on.
- **Fix: SETTINGS > Looks while playing**: for a playthrough that never chose its own Pokemon models, the page opened on "Custom" and the first press to the right changed nothing (since 0.9.1). It shows the right style again.

## 0.9.1

- **Fix: a freeze in very big battles with the Gen 4-7 packs** (a tester's battle in the Cipher Lab froze while it loaded): the game's
  file loader had no room left for the packs' larger file lists and waited forever. It now gets spare room when packs or mods are in
  use; the plain game is unchanged.
- **Fix: the Safari Zone with a language pack**: with a German, French, Italian or Spanish language pack the Safari Zone's wild area
  was not built (the game wrongly thought it too big for the game's memory, because the European disc's files hold the texts of five
  languages). It is now measured as on the USA disc.
- **Mac: real game windows**: the SETTINGS page, the New Game setup and the online pages are now made as the game's own windows on the
  Mac too, as on Windows and Linux since 0.9.0.
- **Fix: replays after talking to your walking Pokemon**: a recording (for example in a bug report) no longer stops replaying after you
  talked to the Pokemon following you. This works for recordings made with 0.9.1 or newer.
- **New Game**: the Custom model order can be chosen again after Battle Revolution first.
- **Mac download**: fixes to how the Mac version is built, found while building 0.9.0.
- **For developers**: a test console that can drive a running test game from outside (never in a normal game).

## 0.9.0

- **Online rooms for more people**: a room can be for two (as before), up to 4 or up to 8 people. Rooms can have
  their own rules, including five clauses from the GameCube games, keep records, and a room setup can be saved and shared as a code.
  The online pages and team pages are drawn as the game's own windows, and a team from your save is picked in the game's own PC box screen.
- **Battles on this PC**: two players at one game with two controllers. In the battle page's Connect row choose "On this PC". The
  same rooms, rules, teams, draft, team preview, result screen and rematch as online; a card hides each player's choice from the other.
- **Auto save** (an option, off by default; never in Original or a Faithful playthrough, with a speedrun timer or online): the game
  saves by itself at a quiet moment, when you reach a new place, after a catch or every few minutes. A small badge shows when it saves.
- **Change looks while you play**: the order of the model sources (Ultra Sun / Ultra Moon, Battle Revolution, the game's own) and
  the pick per Pokemon can now be changed in the middle of a playthrough, in the game and in the launcher.
- **New key items** with the Gen 5-7 Pokemon: the Reveal Glass (Tornadus, Thundurus and Landorus change between their Incarnate and
  Therian Formes) and the Rotom Catalog (a party Rotom takes any of its six forms).
- **The port's own screens look like the game's**: SETTINGS and similar pages are made as the game's own windows and pages, text is
  sharper, and letters the game's fonts lack are made from the fonts' own letters.
- **Mods**: every mod says when it may be switched (any time, at a restart, a mod that only adds a place, or only at New Game). A mod
  that only adds a place can be added to a playthrough that is already going; the Continue question and the Save page's "Places"
  line say what is missing. Mods can offer their own choices on the New Game screen, name the extra assets of your own they need,
  name the oldest version of the port they work with, and build pieces from your own disc with a make script (mods can never contain
  programs). The Mods page has a **Browse** tab that lists the port's community on Thunderstore (it asks before it goes online).
- **Optional mods** (separate downloads, see above): More Player Models (play as Wes, Brendan, Rui or May; needs your own Colosseum disc),
  Pokemon Follow (a Pokemon from your party follows you), Co-op: Player 2 (a second player with controller 2, also beside you in battle),
  Battle Tower and Safari Zone (new places, built from your own disc when you add them). The Battle Tower has Singles and Doubles,
  with your own Pokemon or rentals from the Tower's PC (with the Gen 4-7 packs also boxes and trainers from those generations). The
  Safari Zone has a pond whose water Pokemon swim up to the shore. Pokemon Follow's talk shows in the game's own message window.
- **Fixes**:
  - The first start after an update no longer stutters for a minute or two: the shaders the launcher prepares are now really used
    (this happened after every update since 0.2.2).
  - A freeze or crash when the game was paused in the background (or a port screen was open) just while a battle was loading.
  - More memory for mods and model packs: big double battles with many Gen 4-7 Pokemon could run out of memory and crash.
  - Mod scripts no longer stop working after long play.
  - Text that mods show is split into the game's own message windows by whole sentences, like the game's own talk.
- HD texture maker: it now also makes the interface pictures (battle portraits and faces, HP boxes, type labels, buttons, icons; flat
  art is left as it is), and only pictures that are new or changed are made again.
- Widescreen: the battle's move menu stays at the screen's edge with the command menu (no sideways jump).
- Pokemon XG fixes, a faster sound chip (about 10 %), SETTINGS rows for the controls of players 2 to 4.

## 0.8.17

- Online: the Gen 5-7 Pokemon can be used in online rooms ("Free pick, Gen 1-7", draft and offers from Gen 1-7, teams from a save when the room allows it). Both players need the same Gen 5-7 pack. Players on 0.8.14 to 0.8.16 are refused only in rooms that use them and can still battle you in every other room.
- Online: the Gen 4 pack check now looks at the battle data the game really loaded, so players whose pack came from Battle Revolution and players whose pack came from Ultra Sun / Ultra Moon can meet when the data is the same.
- Gen 4 pack from Ultra Sun / Ultra Moon: 21 moves had the wrong target (Stealth Rock, Trick Room, Roost ...). Fixed, and Feint, Chatter and Metal Burst are flagged as in Platinum. A pack you already made is corrected when the game loads it.
- Gen 4-7 rule sets: older Pokemon now get the abilities they gained in later generations (109 species). Alolan Vulpix and Sandshrew evolve with an Ice Stone (make the Gen 5-7 pack again to get that).
- Gen 5-7 pack (converter 0.2.16, make it again to get this): every form has its own face and PC box picture (the Alolan forms, the East Sea Shellos and Gastrodon, Rotom's forms ...). Aegislash's Blade Forme, Mimikyu's Busted Form, Minior's Core and Zygarde's Complete Forme show their own models in battle. Pansage, Pansear and a few others blink with a properly closed eye.
- Randomizer (code version 16): random TM and tutor moves can also come from the packs, only for Pokemon that learn the move in Sun, Moon or Ultra Sun / Ultra Moon. Codes from before give the same game as before.
- Alola Charm: a Pokemon that has its own Alolan form no longer turns Alolan with it (Kanto Vulpix with a Fire Stone becomes Kanto Ninetales, as in Sun / Moon).
- Pokedex: the Moves page shows the whole move description, and long descriptions of added moves stay inside the box and scroll smoothly. Zoroark shows its Illusion disguise until it breaks.
- XG: tutor moves that are XD TMs (Protect) count for XG tutor compatibility. Gen 4 rules: Crunch and Charge fixed, and the Gen 6 / 7 rules as well.
- New Game: the "Shadow species" row fits on the screen, and there is a new option "one Shadow Pokemon per evolution line".
- The mouse pointer hides after 2 seconds while you play, the screen saver is allowed again after 10 minutes without movement, and the footer buttons look like the GameCube's.
- The launcher's Change looks is greyed out while the game is running (the running game would put the old looks back when it saves). Bug reports now say where the hero was.

## 0.8.16

- Linux: the Pokemon model makers (Battle Revolution, Ultra Sun / Ultra Moon, Colosseum) and the HD texture maker were missing from the 0.8.15 Linux download; they are back. Nothing else changes.

## 0.8.15

- Android: 0.8.14 closed by itself when you pressed Play on some phones (found on a Snapdragon 8 Gen 2 phone with Android 13: the new crash-report stack walk crashed). Fixed. The Gen 5-7 faces maker on Android, which starts the game in the background and sat at "0 of 420", should work again too. Two more Android fixes: a freeze on some Snapdragon phones with Android 15, and a graphics message on Adreno phones that was misleading.
- Battles with move packs: a move that changes stats (for example Acid Spray) could freeze the battle or show the wrong stat picture. Fixed.
- Graphics: a Pokemon sometimes showed another picture in battle (for example another Pokemon's face or the world map on its body). Fixed.
- Gen 4 rules: Seed Flare lowered the target's accuracy instead of its Sp. Def. Fixed.
- More Shadow Pokemon: the Purified number on the save screen and in the Continue question now counts the extra Shadow Pokemon too.
- HD texture maker: broken upscaled pictures (flat, white or garbled ones) are no longer written, and pictures made earlier are checked again and made again if they are bad.
- Bug reports: when exporting you can leave out the recording of the session (they get very large); a very slow start is no longer called stuck so early.

## 0.8.14

- Battles with the Gen 5-7 pack: a move that traps (Infestation, Magma Storm and the like) crashed the game when it hit. Fixed.
- Randomizer: the trainer level option now raises the levels of Shadow Pokemon too (before, trainers' Pokemon were raised but their Shadow Pokemon stayed behind). New randomizer codes use this; codes made earlier give the same game as before.
- Bug reports (F10 and automatic crash reports) now also say what the game is waiting for (which part of the game is stuck, message boxes, the floor's script), so a game that froze can be understood. A small tool, tools/report_symbolize.py, turns the numbers into names.
- Game Boy Advance trade: Pokemon from the Gen 4-7 packs are counted correctly now.
- Pokemon XG with the Gen 4-7 packs: 21 abilities that XG does not have now work as the real ability instead of a stand-in.
- Online: double battle rooms bring your whole team now, not just the first Pokemon. Players on 0.8.13 and 0.8.14 cannot battle each other online: both should update.
- Battle start: a Pokemon without a picture (for example Unown, which the randomizer can put in a trainer's team) no longer freezes the game at the start of the battle.

## 0.8.13

- Saves: restoring a save backup is all or nothing now (before, a blocked file could leave the save of the backup with the old extension file and the launcher still said it worked). Every save, setting and mod file is put in place in one step, so a power cut or another program holding a file can no longer leave half a file. If the save's extra data cannot be written, the game says its own "save failed" message instead of saving half.
- Saves: the launcher's save list finds save folders again when its index file is missing ("Save N (found again)"). Game Boy Advance saves whose newest slot is damaged load the older slot, as the GBA games do, and say so.
- Old Intel graphics (HD 4400 and similar, D3D11): flashing or wrong floors in places such as Gateon Port. A fix picks itself on those graphics cards; the log now also records what the driver offers.
- Android: some phones drew no 3D models at all, only 2D and particles. The game now checks the graphics driver at start-up and picks the way that reads right. Android also asks for sustained performance and a refresh rate the game divides evenly, and the game shows up in the phone's game tools.
- Performance mode now draws at the GameCube's own 640x480 instead of a smaller, softer picture (it still leaves out the in-between pictures of frame rate 60).
- Pictures with anti-aliasing on: the save picture in the launcher, the F10 / crash report screenshot on Linux, Android and Mac, and photo mode came out empty when anti-aliasing (MSAA) was on. Fixed.
- Pokemon XG with the Gen 5-7 pack: Tail Slap and Water Shuriken hit 2-5 times again and Gear Grind twice (moves XG took out fell to Tackle).
- Gen 5-7 pack: Play Nice, Baby-Doll Eyes, Tearful Look and Confide play Charm's animation instead of a near invisible one with a harsh noise.
- Pokemon XG tutor list: ABLE / LEARNED labels (decomp update).
- Moves added by a pack that trap (Magma Storm and the like) now say "... was trapped by <move>!" with their own name, not Sand Tomb's text.
- More Shadow Pokemon: the save screen's Shadow number also counts the snagged extra Shadows; new games can use the catch rate and Shadow moves chosen by XD's own rule (text ending :s).
- Evolution: the reveal after the evolution no longer shows a black screen on every evolution (decomp fix; the evolution takes as long as in the original game).
- Pokemon XG Battle CD 48: a crash in that battle is guarded against.
- Small fixes: some texts lost the backslash of a folder name (a folder showed as one word), a music loop longer than 10 minutes could come out empty, and a few more edge cases found in a second review.
- Online: the plain game plays with 0.8.12 (nothing in battles changed). With the Gen 4-7 packs on Pokemon XG, both players should have the same version.

## 0.8.12

- Ultra Sun / Ultra Moon models: please press Make once again (Extra assets, Ultra Sun / Ultra Moon, Make). Made again, Ho-Oh and Articuno stand in their places in battle (they were drawn high up in the sky), about 20 other Gen 1-3 Pokemon get their right size, and shiny Gen 4 Pokemon such as Gible, Shinx, Luxray, Lucario and Infernape wear their real shiny colours (their own shiny models). The launcher says so on the pack. The old packs still work meanwhile.
- Prize desk on Mt. Battle: in French, German, Italian and Spanish games the desk now sells the Gen 4 Pokemon's items too (it showed only the game's own goods).
- Prize desk: the goods the Pokemon packs add are on pages with every combination of packs (L / R): GEN 4 TMs, EVOLUTION ITEMS, MEGA STONES, MEMORIES & PLATES. The page names are the window's title, in capitals like the game's own. Page 1 is the game's own list, unchanged.
- Randomizer: randomized TMs now show the new move's description in French, German, Italian and Spanish games too (before, only in English).
- Save editor (launcher): on Pokemon XG saves the abilities are shown by name again (they showed as "Ability #70").
- HD texture packs: some large packs were refused with "doesn't unpack correctly" although they were fine (on PC and Android). Fixed; a zip packed in a way the game can't read now gets a plain message saying so.
- Android: the sound is made in bigger pieces and its thread runs at a higher priority, against crackles in busy places.
- Online: 0.8.12 plays with 0.8.11 (nothing in battles changed).

## 0.8.11

- Ultra Sun / Ultra Moon packs: please make them again once (Extra assets, Ultra Sun / Ultra Moon, Make). Made again, Kyogre, Zygarde and Golett / Golurk look right (no more dark bands, white lines or white patches, Kyogre's eyes show), Primal Kyogre has its own colour, and the Gen 5-7 Pokemon can learn the TMs and tutor moves they can learn in Ultra Sun / Ultra Moon (before, most of them could learn only the few they also learn by level up), also on Pokemon XG. The launcher says so on the pack. The old packs still work meanwhile.
- Gen 4 and Gen 5-7 Pokemon: a male Combee no longer evolves into Vespiquen, and Burmy becomes Wormadam or Mothim by its sex; the Pokedex says which sex an evolution needs.
- Pokemon XG with the Gen 5-7 Pokemon: their hidden abilities (Ability Patch) were wrong for many species. Fixed.
- Meowstic: a female Meowstic now has the female look.
- Randomizer and "More Shadow Pokemon": a Shadow Pokemon could have an empty move under a Shadow move, and healing it at a Pokemon Center could leave that Shadow move with 0 PP. New playthroughs fill those moves with moves the Pokemon can learn (codes of older playthroughs work as before).
- Level caps: a new New Game option "Poke Spot Pokemon too": a wild Pokemon at a Poke Spot is never above the level cap.
- Pokedex: a New Game over an old save started with the old playthrough's caught list (and the prize desk sold Mega Stones for Pokemon never owned in the new one). A New Game now starts empty, and lists mixed up this way are put right when you continue.
- Saves: a save that lost its playthrough's setup file ("this save needs its mods") can now rebuild it when you start the game, and a new game whose setup file was not written gets it after all.
- Battle replays: a replay could say DIFFERENT although it played exactly as recorded (a forced switch right before the last Pokemon fainted). Fixed.
- Online rooms: the "Free pick" list showed no Pokemon names. Fixed.
- Launcher: with a controller, "Remove what was made" on the Extra assets page can be reached again in small windows.
- Launcher: a Pokemon XG disc is recognised as XG in every case (it was sometimes taken for the plain game: the plain game's saves and "the disc chosen is Pokemon XD").
- Android: "Add a texture pack (.zip)..." (HD texture packs, also large ones, with progress and Cancel; Remove this pack). Making HD textures needs a PC: the card says so. Picking a disc works in every language of the app.
- Android: the phone's own backup now keeps your saves and settings only (not the packs, caches or logs).
- Online: 0.8.11 plays only with 0.8.11 (on Pokemon XG the hidden ability fix changes battles).

## 0.8.10

- Online: battles and trades can now connect "On the same network" (two PCs at home on one Wi-Fi or cable, no internet needed). Choose "Connect: Over the internet / On the same network" with left / right on the first row of the battle or trade page. The games find each other by themselves; if they don't, press Y and type the other PC's address shown on its screen. Your firewall may ask once to let the game use the network.
- Gen 4 rules: Aqua Ring, Healing Wish, Lunar Dance and the Gen 4 berry heals could stop the game when they healed. Fixed.
- Ultra Sun / Ultra Moon models: Metagross had no eyes (the converter slimmed its body over them). The launcher now asks you to make the Ultra Sun / Ultra Moon packs again (Extra assets, all three: models, Gen 4 and Gen 5-7); made again, Metagross has its eyes and the eyes of other models look right. The old packs still work meanwhile.
- Model picks per species (Looks): a pick for a Hoenn Pokemon (Treecko to Deoxys) used the wrong model, for example Groudon showed Lairon. Fixed.
- Launcher: the Extra assets list keeps a usable height in a small window.
- Android: on some phones the launcher showed blocks instead of letters. The launcher now checks its letters before showing them and picks a font size the phone can draw. The first page also has a "Save a report..." button.
- Older Intel graphics on Windows (Direct3D 11): some floors were drawn black or flickering. Textures are now made at full size only on those chips.
- Online over the internet: when two copies on one PC or on one home network cannot connect, the message now says so and points to "On the same network".
- Ability Patch (Gen 5-7 rules): using it from the bag did not work in a game without script mods. Fixed.
- Critical captures (Gen 5-7 rules) now also happen when you snag a Shadow Pokemon: one shake, then the snag.
- Gen 4 rules with a randomized starter that is not an Eevee: the opening's offer now shows all its choices.
- Dragon Ascent's description now fits the move tutor's box, in every language.
- A boss's Shadow Pokemon given its Mega Stone can Mega Evolve (this is now tested).
- Fast-forward: during loads the game's own timers now count game time; the speedrun timer counts game time while fast-forward is held.
- Online: 0.8.10 plays only with 0.8.10 (the Gen 4 heal fix changes battles with the Gen 4 rules).
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.9

- Updates: a copy unpacked by hand from the Windows download could not update itself (the launcher offered a new folder, then said "this download is not a whole player folder"). The Windows and Linux downloads are now the whole ready folder: unzip it and open "Pokemon XD Launcher.exe" (Linux: "Pokemon XD Launcher.sh"). Copies of 0.8.7 and 0.8.8 update to 0.8.9 by themselves, in their folder or, for a copy unpacked by hand, in a new folder next to it. Your saves and settings are not kept in the game folder, so they stay where they are.
- Walk key: the walk tilt is now measured against the stick's real reach, so the default 50 % really walks (before, it was almost a run).
- Extra assets: a changed XD disc (Pokemon XG, a randomized or modded copy) is now refused in plain words when a pack is made, instead of "index out of range" or "species table not found"; the launcher uses the plain disc it already knows when there is one.
- Pokemon XG: Robo Groudon, Robo Kyogre and XG's Alolan Ninetales and Marowak keep XG's own models when model packs are on.
- Android: when making the models' pictures crashed on Extra assets, the launcher started the drawing again and again (the screen kept opening and closing); now it stops and says so. A crash of the on-screen notices outside a picture is fixed.
- Online: 0.8.9 plays with 0.8.8 (the battles did not change).
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.8

- Fixed: Battle Bingo could crash when the cursor was moved up past the top of the card, and on the PC every Bingo game marked the panel next to the one you won (winning the top-left panel broke the card).
- Battle Revolution and Ultra Sun / Ultra Moon packs: the Pokemon from the packs now learn the right moves from the move tutor (before, Chatot for example was offered Substitute and Dream Eater instead of Mimic, Substitute and Swagger). Packs you already have are put right by the game when it starts; making them again is not needed for this.
- Mega Rayquaza (Gen 5-7 pack, with the Mega Evolution rule): a Rayquaza that knows Dragon Ascent Mega Evolves without a Mega Stone, as in the later games. It learns Dragon Ascent at level 55 and from the move tutor. Make the Gen 5-7 pack again on the Extra assets page to get it.
- Pokemon XG: Pokemon that XG keeps under a second number (Lovrina's Mawile "Kiss", the "Bae" Kirlia and Gardevoir) now count as their species: their Mega Stones work and are sold at the desk, and the Pokedex lists them with their species. A Mega Evolution no longer lowers such a Pokemon's HP.
- Randomizer: when "Eevee family only" gives you Eevee itself as the starter, all eight evolution items are offered again (it was only five).
- Android: "Save a report..." on the launcher's first page puts the logs and settings into one file you can send; the log of a pack making can be saved from the Extra assets page, and the launcher tells you at the next start when a pack making did not finish.
- Online: 0.8.8 plays with 0.8.8 only (the battles changed). Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.7

- Pokemon XG: a new choice on the New Game screen, right under "Level caps": "Level cap: lone bosses let go". It comes on with the level caps (recommended; you can switch it off). On XG, Chobin's Robo Groudon is one level 50 Pokemon: without the choice it keeps the cap at 50 until the Cipher Key Lair, although the bosses in between are at most 45; with it the cap falls back to 45. Playthroughs you already have keep the rule they had.
- Pokemon XG with level caps: the first cap is no longer 1 (the kidnapper's level 1 Pokemon counted as a boss).
- Critical captures with the Gen 5, 6 and 7 rule sets: a Poke Ball thrown at a wild Pokemon can be a critical capture (one shake, then caught), more often the more kinds of Pokemon you have caught. Dialga and Palkia are as hard to catch as in the later games under the Gen 7 rules.
- European discs of Pokemon Battle Revolution and Pokemon Colosseum are now accepted on the Extra assets page.
- Fixed: black or flickering ground (for example outside the HQ Lab) on older Intel graphics.
- Fixed: new randomizer playthroughs with "Abilities of every generation" now really get the newer abilities with the Gen 4-7 rules.
- Pokemon XG randomizer: the TMs no longer change after the first time you continue a new playthrough.
- Fixed: TM names showed "???" after using the cheat menu (with the TM move names setting).
- Pokemon XG: the move tutor teaches the randomizer's tutor moves, and the Pokedex lists the right tutor moves.
- Fixed: with fast-forward the hero could walk through walls.
- Gen 4-7 rules: Rayquaza showed the ability Tangled Feet, and Tangled Feet worked like Air Lock (Chatot, Doduo, Dodrio). The trainers now know what Freeze-Dry, Flying Press and Thousand Arrows do.
- Randomizer: a code made before the Gen 5-7 level-up moves existed now uses the playthrough's own level-up moves for the trainers' Pokemon.
- Nuzlocke: a lost Pokemon can no longer be put into the Purify Chamber.
- Android: making the Battle Revolution pack inside the app no longer stops at the very end; the sound breaks less often with Performance mode off.
- Online: 0.8.7 plays with 0.8.7 only (the battles changed). Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.6

- Online: rooms with the Gen 5, 6 or 7 rules work now. The game said "a restart is needed" and offered only Back; it now restarts into the room. When a restart alone can't help, the page names what is missing (a mod, the Gen 4 pack, another game version).
- With the Gen 4 rules, Pokemon now learn their Gen 4 level-up moves. With a Battle Revolution disc the lists come from the disc (make the Battle Revolution pack again; the launcher says so), otherwise from built-in lists that are the same.
- Fixed: Gen 5-7 cries (Brionne, Lampent and others) and the Gen 4 cries made from Ultra Sun / Ultra Moon sounded distorted, with noise on the right side. Make the Ultra Sun / Ultra Moon pack again to get the clean cries; the launcher says so.
- Fixed with the same new pack: Freeze-Dry is super effective against Water Pokemon, Flying Press counts as Fighting and Flying, and Thousand Arrows hits Flying Pokemon.
- Ultra Sun / Ultra Moon: digital copies (.cia) made with GodMode9 are now read correctly (they were all turned away as "cut short"), and a .cia that is still encrypted now says so plainly, with the way out (export a decrypted .cia).
- Packs made again are a few percent bigger: they now also keep each Pokemon's walking and running animations, for a later feature.
- Online: 0.8.6 plays with 0.8.6 only. Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.5

- Two rare battle crashes on PC are fixed in the game code itself: a trainer's choice of move in some battles (seen in a multi battle where one side was down to its last Pokemon) and a stat-lowering move against a Pokemon that protects itself.
- A Mega Evolved Pokemon stays Mega when it is switched out and back in, as in the Gen 6 and 7 games, and a Mega that levels up in battle keeps its Mega stats.
- Gen 5-7 Pokemon whose shiny look is more than other colours (Emboar, Shiinotic and others) now show their real shiny model. Make the Ultra Sun / Ultra Moon pack again to get them; the launcher says so.
- Fixed: the Mt. Battle prize desk crashed when it was opened a second time, and its Mega Stones page did not show the stones of the Pokemon you own.
- Randomizer: the trainers' levels can now also be raised by +75% or +100%.
- Pokemon XG with the randomizer: random TMs and tutor moves were all status moves. New games now get moves of every kind, and a game already started gets them the next time it is continued (a short note says so; nothing else in the game changes).
- Android: starting a New Game with the Gen 4 or Gen 5-7 packs and newer rules no longer runs out of memory on phones.
- Android: the Gen 5-7 pack can now be made on the phone itself. This is new and slow: on a test device the pictures step alone took about 3 hours (real phones may be faster or slower). "Use a pack from a PC" stays the quick way.
- Android: a disc or dump picked from the Downloads folder opens again, the app now says at the next start how the previous run ended, and vibration on a button press can no longer stop the app.
- Online: 0.8.5 plays with 0.8.5 only. Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.4

- Fixed: a crash when opening a Pokemon's summary with a UK, German, French, Italian or Spanish language pack in use (the ribbon page).
- Pokemon XG: Mega Evolution and battle forms work properly in battle now. A battle no longer crashes when a Pokemon is sent out after a Mega Evolution, the moves aimed at a Mega later in the turn are no longer lost, and a trainer no longer sends out the same Pokemon a second time.
- The Gen 5, Gen 6 and Gen 7 rule sets: a new playthrough now learns moves by level as in that generation (Pokemon 1 to 493). Playthroughs started before keep the moves they had. The Ultra Sun / Ultra Moon pack maker offers to make the Gen 5-7 pack again (it then holds the Gen 7 lists); without that the port's own copy of the lists is used.
- The menus and buttons drawn over the game take one drawing step less per picture. This is meant for phones and tablets; on a PC you will not notice a difference.
- Online: 0.8.4 plays with 0.8.4 only. Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.3

- Fixed: a crash in battle when a trainer's Shadow Pokemon had more Shadow moves than normal moves (the New Game choice "More Shadow Pokemon").
- Fixed: a stop in battle ("Game data used GameCube address ...") when a move that lowers stats was used on a Pokemon that was protecting itself (Protect, Detect).
- Android (beta): the Battle Revolution, Colosseum, language and Ultra Sun / Ultra Moon makers now work with a disc picked in the phone's file picker (they stopped with "disc image not found").
- The port's own Gen 4 and Gen 5-7 packs no longer open a mods window at every start when some of their pictures are missing; it is one line in the log instead.
- Enhanced: the Mega Evolution light show is now on by default (Original: off, as before).
- Android (beta): "Match the window" draws at twice the GameCube's size at most, which runs smoother on phones; the bigger sizes can still be picked by hand.
- Touch buttons are finished and work on every system, also on PC touch screens (they show once you touch the screen): X and Y sit round A, an option to vibrate on each press (Android), rows on the game's SETTINGS page, the Purify Chamber's L, R and Z in the "few buttons" layout, and a Touch buttons tab on the launcher's Controls page. On Android one back gesture is now one back (the pause list no longer opens and closes at once).
- Online: 0.8.3 plays with 0.8.3 only. Older versions are turned away with a clear message on both sides.
- Thank you to everyone who sent bug reports and crash reports.

## 0.8.2

- The Eevee evolution offer shows full-body pictures for Leafeon, Glaceon and Sylveon too (also with only the Ultra Sun / Ultra Moon packs).
- Shiny Gen 4-7 Pokemon now get their own shiny colours from your Ultra Sun / Ultra Moon dump (make your packs again once); Pancham and others have pupils again.
- Android (beta): phones where the game said its memory spot was taken (like the Retroid Pocket 6) now get a second way to start (beta; tell us if it works).
- Fixed: the New Game screen's randomizer count no longer keeps everything it read in memory: it reads each game archive once and gives the memory back (this is what made the Enhanced look run out of memory on some phones). The count still shows as before.
- Online: 0.8.2 plays with 0.8.2 only. Older versions are turned away with a clear message on both sides.

## 0.8.1

- Fixed on Windows: "Make models and Gen 4 pack" (and the other Battle Revolution model makers) crashed at once in 0.8.0, because one of the program files in the 0.8.0 download was built damaged. The file is fine now, and the build checks every program file before it is packed. If the converter ever does crash, the launcher now says so in plain words and keeps the log of the failed Make (extra_assets\pbr.log).
- Fixed: closing the game window while a port menu was open (and its menu music playing) ended in a "Stopped (abort)" crash report. It closes cleanly now.
- Fixed: a possible crash in double battles when a Pokemon changes form in battle (could not be reproduced here; the battle picture's list is now kept in order).
- Fixed: CONTINUE with the "New Game setup" screen turned off: a save that has Gen 4 Pokemon, played without the Gen 4 pack, now gets the same clear message as with the screen on, instead of going on.
- Fixed: a CONTINUE that the title menu never saw (the button press arrived a moment too early) is now caught when the first map opens, so the save's rules, timer and challenge settings still get set up.
- PC launcher: Extra assets page, "Export packs for a phone" makes one zip of the packs you built on the PC (Gen 4 / Gen 5-7 pictures and models, HD textures you ticked), ready to import in the Android app.
- Android (beta): a "Getting the graphics ready" page with a progress bar prepares the game's shaders once at the first start, so the first visits to new places stall less (B skips it). Performance mode is on by default on phones (you can turn it off in Settings; the PC is unchanged). The launcher fits a phone better (wrapped preset labels, stacked look-preset buttons with phone wording, an upright mods list, the bug-report hint says where the pause menu button is). Soft reset (B + X + Start) restarts the app cleanly.
- Mac (new, not yet tested on a real Mac): the HD texture maker is in the Mac app now (launcher, Extra assets, Make HD textures), and save states are switched on again. Please report problems.
- Online: 0.8.1 plays with 0.8.1 only. Older versions are turned away with a clear message on both sides.

## 0.8.0

- Prize desk and Arceus Plates: the prize desk shows its goods on pages (L / R, or Q / W): page 1 is the game's own goods exactly, then Evolution items, Mega Stones, and Memories & Plates (also on XG). The 17 Arceus Plates are sold there (Gen 4 rules or later; the Pixie Plate with Modern types) for 10,000 coupons each. With the Gen 4 / Gen 5-7 Pokemon on, an Arceus holding a Plate takes the Plate's coloured form (in battle, and in the party, summary and PC outside battle), its type changes with it, Judgment takes the Plate's type, and any holder of a Plate gets +20% power on the Plate's type. The prize desk's list is no longer cut at 60 goods: the last Gen 4 TMs show now.
- More forms from your Ultra Sun / Ultra Moon dump: Deoxys, Wormadam, Giratina Origin, Shaymin Sky, the Therian genies, Kyurem Black / White, Keldeo, Meowstic, Pumpkaboo / Gourgeist sizes, Zygarde 10%, Hoopa Unbound, Oricorio, Lycanroc, Necrozma, Floette Eternal and Magearna, plus look-only sets: Unown (28 letters), Vivillon (20 patterns), Furfrou (10 trims), Pikachu's 7 caps, Burmy cloaks, Shellos / Gastrodon, Deerling / Sawsbuck seasons, Genesect drives, Flabebe / Florges colours and Minior colours. A new setting, Random looks (Enhanced), gives a new Pokemon a random look from its set; it does not touch the game's random numbers. IMPORTANT: your Gen 4-7 packs must be made again (Launcher, Extra assets, Make again; the launcher says "Out of date"). Old packs keep working until then; saves made with the old packs keep their Pokemon. Making them again takes a while (about 20 minutes on a busy PC) and adds about 30 MB.
- The Gen 4 Battle Revolution faces have their own pictures (before, Chimchar, Monferno and Infernape showed Deoxys faces and Piplup showed Bonsly's). Every converted model keeps its full size box, so the PC box previews are complete and centred.
- HD texture maker: a button in the launcher (Extra assets, Other) makes a sharper copy of the game's 3D pictures from your own disc, without playing it. It asks before it downloads the upscaler (Real-ESRGAN, with its licences), works at 2x or 4x, can be stopped and continued, and keeps the original colours. The settings HD textures and HD texture pack switch the pictures live, in the middle of the game, without changing the game's random numbers. Windows and Linux; it is not in the Mac build yet. A whole game at 2x is about 1 GB and about an hour on a busy PC.
- Randomizer (code version 9; old codes make exactly the same game as before): it can change the teams of Mt. Battle and the Orre Colosseum (each with its own switch; every team follows the battles' own rules); you can leave whole generations out; a new row "Abilities of every generation" gives the Gen 4-7 Pokemon other abilities too (Gen 4 abilities only with the Gen 4 rules, Gen 5-7 abilities only with a Gen 5-7 rule set); Battle CDs, Battle Bingo and Quick Battle are never randomized. Every new row is explained on the New Game screen.
- More Shadow Pokemon: Mt. Battle's 100 trainers can have Shadow Pokemon too, counted separately from the story's (each place gets the percentage of its own possible Shadow Pokemon; the New Game screen shows the real number, on the plain disc 100% is 201). A Shadow Pokemon you do not snag in Mt. Battle is still a Shadow Pokemon the next time you fight that trainer; one you snagged shows up as a normal Pokemon.
- Save editor: ability names and a one-line description for every ability (also the Gen 4 and Gen 5-7 ones, with the hidden ability), a Form row (Alolan forms, Rotom's appliances and the other forms of the packs), and Arceus follows its Plate (give it a Plate and its form changes; pick a form and the matching Plate is put in its hand). Make Shadow turns a Pokemon into a Shadow Pokemon, with 256 extra Shadow rows. Anything that changes the game marks the playthrough, as before.
- More PC boxes: up to 32 boxes.
- Stream overlay (off by default): your party as files for an OBS page, in three looks (Battle belt, Showcase, Native XD), with 3D pictures, moving pictures, and launcher buttons (Open overlay folder, How to use it in OBS). A guide is in the download (Stream overlay guide).
- Save states (experimental, off by default, Windows and Linux; the Mac comes later): save the whole game at any moment and put it back, four slots with a picture, place and date (key F1, or SAVE STATES in the field menu). Using it marks the playthrough like a cheat. Not with mods, a speedrun timer or online.
- Fixed: Poke Spots gave only Munchlax; the spot's normal Pokemon never appeared (in every version since 0.3.5, also with the randomizer or the packs). The spot lists are made from the disc at each start, so your save is fixed at once.
- Fixed: a freeze in the Purify Chamber ceremony with the Gen 4 or Gen 5-7 Pokemon (the game's drawing buffer was too small for the bigger models; with such models it is 1 MB now, the plain game is unchanged).
- Fixed: CONTINUE did not switch on the playthrough's rules (Gen 4 Pokemon, Nuzlocke, level cap, and so on) when the New Game setup screen is off (the Original preset, or "New Game setup screen" off in Settings), also after the "Faithful or Enhanced?" question. Now every way into CONTINUE sets them up. Your lists were never emptied, only the rules were not watching in such a session.
- Gen 5-7 models that are flat or long (Stunfisk and the like) are now sized correctly in the game (converter 0.2.7: make your packs again, as said above).
- Fixed on XG: the Gen 4 evolution items (Electirizer, Magmarizer and the like) blocked their own Pokemon's evolution.
- Fixed: the Meganium face in the party list and its small picture in the PC box shown for Plate-form Arceus.
- Online: a guest who is refused by a room now sees why (both versions named; the host's other reasons shown). The challenge check on the New Game screen under Faithful is back.
- The New Game screen and the other switch rows: the right button changes the value too. UP from the top of the field menu goes to SETTINGS (it went to EXIT).
- Mods: a mod can say it needs (or recommends) your own extra assets. Rooms for modders (experimental): your own glTF models as room parts, pieces from other rooms, changing a room of the game, extra entrances, and a plain message at CONTINUE when a save used a changed room. The guides are in docs/modding. No example room yet.
- Android (BETA, testers wanted): Pokemon XD PC now also runs on Android phones, tablets and BlueStacks, as one .apk file (arm64 and x86_64), in the same releases. It has on-screen touch buttons (three layouts you can move and resize), a pause list, a phone launcher with the same settings, saves, mods and updates as the PC. It is a beta: it can still crash, freeze or stutter, and not every phone has been tried. You need your own disc image on the phone, and Android 9 or newer. The app is not in the Play Store (allow "install unknown apps" once). On the phone you can make the packs yourself (Battle Revolution Gen 4, Colosseum, languages, Ultra Sun models and Gen 4; the Gen 5-7 pack still has to be made on a PC). Want to help test? Join the Discord (link at the top of this page), say which phone you have, and send the bug report (pause list, BUG REPORT) when something goes wrong.
- Online: 0.8.0 plays with 0.8.0 only (the battles changed). Older versions are turned away with a clear message on both sides.

## 0.7.7

- Gen 5-7 abilities: with a Gen 5, 6 or 7 rule set on, the abilities whose effect is in the game now say what they do in the summary (before, they all said "No effect with the XD rules." although they have worked since 0.7.1). The nine that only matter next to an ally say "Works in double battles only."; the ones that still have no battle code say "Its effect isn't in the game yet."
- Galvanize, Liquid Voice, Aerilate and Refrigerate now change the move's type, for the type chart and for the same-type bonus too.
- Gen 5-7 moves: the moves the Gen 5-7 pack adds are physical or special by their own category when the physical/special split is on (Struggle Bug is special, Flame Charge is physical), also on XG.
- Wonder Guard no longer lets a Shadow move hit through it when the Pokemon holding it is a Shadow Pokemon (a Shadow Shedinja; it only comes up with the randomizer or More Shadow Pokemon).
- Feebas: with a Gen 5, 6 or 7 rule set it evolves into Milotic when it levels up holding a Prism Scale (a new item, sold at the prize desk with those rules; the scale is used up). In the plain game nothing raises its Beauty, so it never evolved.
- Modern types: Fire against Fairy is neutral now (it was resisted).
- Purify Chamber: a crash is fixed.
- A crash on busy scenes with many Ultra Sun / Ultra Moon models (more likely at 4x resolution) is fixed: the game no longer stops when a frame's graphics memory is full.
- Closing the game after using the music at normal speed in fast-forward no longer ends in a "stopped" report.
- The start log has one line for the bigger models of the extra-assets layers instead of one line per model.
- The randomizer is explained on the New Game screen: every option and every choice has a description page (long ones have several pages: turn them with R / L, or X / Y where those are taken). A Randomizer guide button in the launcher (Preset page and Save page) opens "Randomizer guide.txt" from the game folder.
- Sound: the reverb (the echo in caves and rooms) now runs the game's own code instead of a stand-in, so caves and rooms sound a little different from 0.7.6.
- Online: 0.7.7 plays with 0.7.7 only (the battles changed). Older versions are turned away with a clear message on both sides.

## 0.7.6

- More Shadow Pokemon is now a percentage: Off, 10%, 25%, 50%, 75% or 100% (it replaces A few / Many / All). It is the share of the Shadow Pokemon that are possible: a story trainer's own Pokemon turns into a Shadow Pokemon (a trainer's Dustox becomes a Shadow Dustox, with the same level, moves and item, and you snag and purify it as usual; no other species is swapped in). No species is a Shadow twice in the whole game: a Pokemon whose species is a Shadow already (the game's own ones included) is skipped and the trainer's next one is used, so 100% is every species the story trainers have that is no Shadow yet. On the USA disc with the original Pokemon: 10% makes 12, 25% makes 29, 50% makes 59, 75% makes 88 and 100% makes 117; with the randomizer the numbers are those of your code's randomized teams. The New Game screen shows the real number for your choice. Each trainer's lead comes first, then the second and third, spread through the story, so a trainer can have several Shadow Pokemon and you can snag more than one in a battle (the Snag Machine needs a turn to recharge). Mt. Battle and the Colosseums never get Shadow Pokemon.
- A game you started with A few, Many or All in 0.7.5 stays exactly as it was (a game started with "All" keeps its 44).
- A save made with a percentage in 0.7.6 can't be opened by 0.7.5 or older: they say so and change nothing on the card. The Shadow Pokemon past the game's own list (more than 44 extra ones: 50% and up) are kept in a small extra file next to the save; it goes with the save when you back it up or move it.
- Not yet for those Shadow Pokemon past the game's own list: trading them (PC trade, GBA trade) and online battles. The game says why and refuses them.
- Pokemon XG: the Gen 4-7 Pokemon now have their own cries (they used the cry of the Pokemon they stand in for).
- The save info no longer lists "Gen 4 rules" next to a Gen 5/6/7 rule set.
- Online battles are unchanged: 0.7.6 plays with 0.7.5.
- Thanks to everyone who asked for this one.

## 0.7.5

- Online battles: when your Pokemon fainted in a room, the game sent the fainted Pokemon out again instead of opening the party menu, until the battle broke. The party menu now opens, is drawn, and refuses a fainted Pokemon or one already in battle. (0.5.0 to 0.7.4)
- Online battles: your whole team fights in single rooms (up to six); before, only the first two took part. The bag also opens in rooms, and a drawn battle says it was a draw instead of "the connection was lost".
- Online battles: 0.7.5 only meets 0.7.5 (the battles changed). Older versions are turned away with a clear message on both sides. A room also says which pack differs (Gen 4 or Gen 5-7) when two players' packs don't match.
- Fairy type: with "Modern types" on, the Gen 5-7 Fairy Pokemon and forms (Sylveon, Flabebe, Xerneas, Mega Gardevoir...) are Fairy now; before they kept their old type. Without the rule they keep the old types, as before.
- Poke Spots: Gen 5, Gen 6 and Gen 7 each add five Pokemon a spot (three common, one rare, one starter), and with Gen 7 the Alolan Geodude, Diglett, Sandshrew (Rock), Vulpix, Meowth (Oasis), Rattata and Grimer (Cave). Only the generations your playthrough has; a Pokemon already waiting at a spot stays.
- Poke Spots: with Gen 4 and Gen 5-7 Pokemon on, a warning window at every start ("esabapokemondata ... no #3") is gone, and the chances add up again (the last Gen 5-7 Pokemon of each spot could never appear). No need to make your pack again.
- Alolan Rattata made from your Ultra Sun / Ultra Moon dump was invisible in battle and in the summary; it shows now, with the packs you already have.
- Ultra Sun / Ultra Moon packs (press Make again once; the launcher says "out of date", older packs still work): the Gen 5-7 Pokemon that evolve by a stone, a trade, a held item or a condition (Sachet, Whipped Dream, knowing a move...) evolve the way they should, and the prize desk sells the items they need. Spiritomb's face shows through its shell; Magcargo, Dusknoir, Finneon, Umbreon, Dialga and six more have their right colours; Munchlax gets its own pictures and can be picked as a starter again.
- Playing online with Ultra Sun / Ultra Moon packs: both players make the pack again, a re-made pack doesn't match an older one.
- Double battles with Gen 4-7 moves: moves aim at the right targets (Dark Void puts both foes to sleep, Aura Sphere hits one).
- Pokemon XG: the Gen 4 and Gen 5-7 Pokemon show their own faces and PC box pictures (Gothita had Mew's face).
- The opening's Eevee offer: a picture that came out wrong on your PC (a white box) is drawn again, or the Pokemon's face is shown.
- Controllers: the launcher shows every controller the PC sees, and "Set it up..." makes a button list for one the program doesn't know yet (you press each button once).
- Making the pack no longer says "64 Pokedex pictures are missing" every time (those were empty rows, not Pokemon).
- Bug reports (F10) also list the textures in use, to find missing or white pictures.
- Thanks to everyone who tested and reported bugs.

## 0.7.4

- Two copies on one save: starting a second game on a save that is already open now says which save, folder and program holds it, and offers "Try again", "End the other copy", "Play without the card" or "Quit". A copy that is refused no longer blocks the first one, and a restart that hangs is ended by itself after a minute.
- Long Pokemon names: Gen 5-7 names of 11-12 letters (Fletchinder...) show whole in battle, the party list and the summary, not cut at 10 letters.
- The little pop-up at the left edge (new mail, info, a Pokemon ready to purify) no longer shows the Purify Poke Ball on top of the mail picture.
- The loudest Gen 4 and Gen 5-7 cries from your Ultra Sun / Ultra Moon dump (Dialga, Giratina...) are brought down to about the game's own volume. In Enhanced the sound output also has a soft limiter for the loudest peaks (off in Original and Faithful). Packs made before this say "out of date, make again": press Make once on the Ultra Sun / Ultra Moon card.
- PC box and party pictures of the Gen 4 and Gen 5-7 Pokemon made from your Ultra Sun / Ultra Moon dump are drawn from their own models, so Dialga no longer shows Raikou's picture (same "make again" for older packs).
- Ultra Sun / Ultra Moon eyes: the eyes of Zoroark, Zorua, Shuppet and others are drawn properly (same "make again").
- Playing online with Ultra Sun / Ultra Moon packs: both players press Make again, a re-made pack doesn't match an older one.
- GameCube controller adapter: when it is not found, the launcher and the game's log now say why (in use by another program, a wrong driver, not listed by Windows, the library missing), the launcher tries again while the Controls page is open and lets go of the adapter while the game runs.
- Save editor: every nature shows its name and what it raises and lowers ("Adamant (+Attack, -Sp. Atk)"), also in playthroughs with mods, the randomizer or Gen 4 / Gen 5-7 rules. "Add" finds its template Pokemon in your party and PC boxes and accepts a purified former Shadow Pokemon.
- The Custom randomizer starts with "Trainers: moves = natural (by level)".
- Pokemon XG: the Gen 4 pack's unused shop rows are no longer added to XG's shops, and the randomizer gives XG's first Shadow Pokemon the moves of their real level. Randomizer codes for Pokemon XD make the same game as before.
- With the Gen 4 / Gen 5-7 Pokemon on: Pokemon XG's prize desk now also sells the Gen 4 evolution items (with the Gen 4 Pokemon) and, with the Gen 5-7 Pokemon and the Mega Evolution rule on, the Alola Charm and the Mega Stones of Pokemon you have caught. The opening's Eevee offer on XG gets Leafeon (Leaf Stone) and Glaceon (Ice Stone) as on XD, and with the Gen 5-7 Pokemon, on XD and XG, Sylveon (Eevee + Shiny Stone).
- Frame rate above 60: the in-between pictures stop when their time is used up and follow what the sound card has queued, so a slow PC should crackle less.
- The sound chip's busiest loops run as hand-written code (about 1.4 times faster, sound unchanged to the last bit).
- The graphics-command reading skips re-checking texture memory that nothing wrote to.
- The Linux download is less than a third of its old size (debug information and the old converter are taken out; crash reports still name the functions).
- The Ultra Sun / Ultra Moon converter in the download is now only the fast one; the old slow Python one is no longer included.
- Developer menu: "give <species> <level> shiny" and "giveshadow" for testing.
- Thanks to everyone who tested and reported bugs.


## 0.7.3

- Save editor (launcher: Save, open a save, Edit save...): change your Pokemon (species, level, moves, IVs, EVs, item, nature...), your trainer (name, money, Coupons, play time) and your bag; also Japanese saves. Nothing is written until you press "Save changes", and the save as it was goes into the save backups first. A change that alters the game marks the playthrough as "cheats used" (no competitive online rooms, no valid speedrun); nicknames, names and moving Pokemon around do not. A Pokemon traded from a "cheats used" save says so first.
- Choose your starter (New Game screen, Enhanced): pick any Pokemon your playthrough has instead of Eevee, and with "Two starters" a second one. A page with search and a jump per generation opens after the name entry. A chosen starter marks the playthrough as "cheats used".
- Gen 4 Pokemon made from an Ultra Sun / Ultra Moon dump get their own faces and cries (Leafeon no longer shows Umbreon's face, Cranidos no longer cries like Wartortle). The launcher says "out of date, make again": press Make once on the Ultra Sun / Ultra Moon card (about 10 minutes).
- Abilities and moves: Illusion, Delta Stream's strong winds, Sky Drop (with its rules: it fails on Flying types, Pokemon of 200 kg or more and behind a Substitute), Phantom Force / Shadow Force can't be hit while gone, a wild Pokemon with Wimp Out or Emergency Exit runs away, and Imposter shows the copied Pokemon.
- New setting "Controller in the background": a controller keeps working while the game window is not in front (off by default; controllers only, never the keyboard).
- Smoother sound above 60 frames a second on slower PCs.
- Linux: the GameCube controller adapter library comes with the download.


## 0.7.2

- Fixed: the game stopped when entering Kaminko's House (and could stop in other busy scenes). It hit every 0.7.1 player, with or without extra models.
- Fixed: a missing name no longer crashes shops, item use, evolution or battle messages; it shows "????" instead.
- Fixed: "can't load or save" after making the Battle Revolution models in a playthrough with Gen 5-7 Pokemon (the save check no longer looks at picture numbers; nothing in the save had changed).
- Fixed: bug reports no longer contain the Windows user name (also with a portable game folder, or a disc on OneDrive, the Desktop or Downloads).
- Fixed: "????" items with the randomizer on Pokemon XG. New randomizer codes only give real items on XD too; old codes still give exactly the same game.
- Fixed: making the Ultra Sun / Ultra Moon pack works again with an XD disc in .rvz, .gcz, .wia or .ciso format.
- Fixed: making the Gen 5-7 pack no longer fails as a whole when some Pokedex pictures can't be drawn (they show "?" and are counted; making the pack again fills them in).
- Fixed (Linux): the language pack, Gen 5-7 pack and other helpers no longer fail with "exit code 127".
- Fixed: updating from a very deep folder on Windows; a Colosseum save import or GBA trade no longer loses Strategy Memo entries.


## 0.7.1

- Runs better on weaker PCs: threads that only wait now sleep, the sound held back after a stutter shrinks back sooner (so sound stays in step with the picture), less work in the graphics translation and the cutscene video, and the sound chip about 20 percent faster (the sound is bit for bit the same). The log says at start-up whether this PC's graphics were prepared by the launcher.
- Fewer freezes in the first battles: the launcher prepares the graphics the Battle Revolution models need too.
- Hidden abilities in the Gen 5, 6 and 7 rule sets: a wild Pokemon at a Poke Spot has it 1 time in 20, and the Ability Patch from the Mt. Battle prize desk gives any Pokemon its hidden ability.
- More abilities: Unnerve, Cursed Body, Harvest, Cheek Pouch, Imposter, Infiltrator (also past a Substitute), Corrosion, Dancer, Wimp Out and Emergency Exit (your own side), Power Construct, RKS System (17 Memories at the prize desk). Two-turn and trapping moves: Freeze Shock, Ice Burn, Geomancy, Phantom Force, Shell Trap, Beak Blast, Thousand Waves, Spirit Shackle, Anchor Shot. Not yet: Illusion, Sky Drop, Delta Stream's weather.
- Gen 5-7 Pokemon also work on Pokemon XG.
- A cheat menu (Enhanced): switch on "Enable cheats" in SETTINGS, then F5 (or hold L + R and press START) opens it: catching, EXP multiplier, money, items, Rare Candies, shiny chance, perfect IVs / EVs, no damage, win battles, instant purification. A save that used cheats is marked; it can't join competitive online rooms.
- The Ultra Sun / Ultra Moon converter is now built into the program: about 3 times faster and uses far less memory.
- A decrypted digital copy (.cia) of Ultra Sun / Ultra Moon works like a cartridge dump.
- Nintendo's GameCube controller adapter is found (Windows needs the same driver Dolphin uses).
- Mods can add up to 4096 new Pokemon, moves and items each (was 1024).
- Fixed: a crash at New Game when both the Battle Revolution and the Ultra Sun / Ultra Moon models were made; new Pokemon showing blank (no name) with Gen 5-7 and the Fairy type both on; Gen 4 Pokemon missing their Ultra Sun / Ultra Moon models and a very long "check your mods" box; endless restarts when a New Game's Pokemon could not be loaded (XG); a plainer message when an antivirus removed the game's program; Pokedex pictures no longer caught mid-blink.


## 0.7.0

The big one. Parts marked "needs" use a disc or dump you made yourself; nothing from them is included.

- **Gen 5, 6 and 7 Pokémon** (314, Victini to Zeraora): species, 261 new moves, about 110 new abilities, cries, models and round face pictures, made from your own Pokémon Ultra Sun / Ultra Moon (3DS) dump (needs). Alolan forms, **Mega Evolution** (a Z-button row in the move menu; Mega Stones at the Poké Coupon desk) and Primal Groudon / Kyogre. Battle forms change in battle (Aegislash, Mimikyu, Wishiwashi, Minior, Darmanitan, Meloetta, Greninja). Not complete: some new abilities and moves say "no effect in this game yet", and Z-moves only do damage.
- **Ultra Sun / Ultra Moon models** for the Gen 1-4 Pokémon too, and the **Gen 4 Pokémon can be made from that dump alone** (no Battle Revolution disc needed). Gen 4 moves, abilities and items now show in French, German, Italian, Spanish and Japanese.
- **Rule sets**: XD, Gen 4, Gen 5, Gen 6 and Gen 7, the Pokémon generations you want, and **Looks** (which model source to show, in your order, with a pick per Pokémon), on the New Game screen and in online rooms (Enhanced).
- **Pokédex** (Enhanced): the PDA's Strategy Memo opens a Pokédex for all 807 Pokémon, with details, stats, moves, evolutions, where to find each one and Ultra Sun / Moon entry texts (needs the dump). Original keeps the game's own Memo.
- **Native-looking menus**: SETTINGS in the field menu and the title, the EXTRAS box, the New Game window and the MODS page are drawn in the game's own style.
- **Battle replays**: keep your battles, play them back with pause, speed control, a replay bar and a free camera. Online battles save a file on both PCs.
- **Online formats**: Sleep clause, team preview, a battle clock and plain refusal screens. 0.6.1 players can still join a classic room.
- **More Shadow Pokémon** (New Game option, Enhanced): Off / 10% / 25% / 50% / 75% / 100% of the possible Shadow Pokemon: the story trainers' own Pokemon become Shadow Pokemon.
- **Modding** is much bigger (battle effects, sounds, textures, scripts in Luau, stories, bigger lists, a check-and-pack page, "Reload mods" without restarting). The [Modding Guide](modding/README.md) and a [guide for AI helpers](modding-ai/README.md) are in this repository.
- **Speed and looks**: cheaper graphics work, lighter fast-forward (music can stay at normal speed), frame rates above 60, optional FXAA / MSAA / texture filtering (off by default).
- Start options and a clear choice of where your data is kept; Japanese text for the port's own screens (machine-made).
- Fixed: the thin grey line down the battle menu in widescreen; a rare crash while taking a save picture; the icon maker no longer stops on a model that loads late.

## 0.6.1

- **Gen 4 Pokemon and Gen 4 rules are two separate choices.** You can use the Gen 4 Pokemon without the Gen 4 rules, and with the rules off the Gen 3 abilities work as before. Gen 4 Pokemon also work in Pokémon XG.
- **Performance option** (Settings) and smoother play on weak PCs: the sound chip now runs on its own thread.
- Fixed: Magmortar's colours (re-make the Battle Revolution models in the launcher: Extra assets says "Out of date: make again"); Deoxys invisible with the Spanish language pack (re-make the language pack).

## 0.6.0

- **Pokémon XG** (the fan romhack) can be played from your own XG disc, with the randomizer, the challenges and online XG-to-XG battles and trades.
- **Japanese language pack**: build it from your own Japanese disc (Extra assets in the launcher) and play the game in Japanese.
- **Japanese and European save import**: saves from Dolphin or a GameCube memory card can be brought in.
- **Discord presence** shows what you are playing and for how long (a setting, on by default).
- The port's own code is now under the **MIT license** (earlier releases stay CC0).
- Fixed: online double battles (the host can choose moves for both Pokémon again); Japanese name entry (the name shows once, on its boxes); Pokémon XG (trainers judge benched Pokémon as XG does on Dolphin, and a Pokémon with Download no longer freezes the game); the weather tint in widescreen; a black first picture after pausing.

## 0.5.0 to 0.5.6

New in 0.5.6: no more game closing by itself at the start of some randomizer battles (a trainer's Pokémon that knew Conversion); the title screen now appears with a language pack and the Gen 4 rules together (and the loading screen says so if a title ever fails to appear); no more black ground with Resolution set to Match the window when the window's height isn't a multiple of 5; and the lightning at Kaminko's house is fixed.

New in 0.5.5: the Mac launcher no longer closes right after opening when you have a save (and keeps a log file); the Strategy Memo's cry screen shows the right waveform for every Pokémon; and the Mac first-run report no longer reports false problems when Apple's developer tools are not set up. Mac players: approve the new version once in System Settings > Privacy & Security > Open Anyway.

New in 0.5.4: Linux and Mac no longer crash when a Pokémon levels up and learns a move while it already knows four; the loading screen can no longer stay stuck after a restart (the title menu is pressed again, and handed to you with a note if the game still does not start); and folder names with accents no longer break the language pack or starting the game (Windows 10 1903 or newer).

New in 0.5.3: online battles no longer drift apart after the first turn (both PCs now agree on the arena and the random
numbers first), rooms with one Pokémon per side fight singles, the joiner's battle menus are no longer piled up with the
widescreen edge menus on, and saves made with the randomizer or the Gen 4 rules can host a room. A loading screen with music now
covers the lobby's automatic menu presses. Preparing the game for your PC now runs hidden in the background, explains itself,
is safe to interrupt and lets you press Play meanwhile. The updater now handles flat folders (it sets up a proper one beside it) and hints when the game sits in OneDrive.

New in 0.5.2: making an online room with the Gen 4 rules now offers to restart into the room (0.5.1 refused), and
on newer Linux versions the game no longer stops at about every second start with "Could not place the game's memory".

New in 0.5.1: a fix for the quick black flashes some players saw every second or two while playing 0.5.0.

New in 0.5.0:

- **Online friend battles** in VS MODE: one of you makes a room, the other types its code. Both PCs run the battle and
  only the button presses travel, encrypted, straight between the two PCs (no server of ours). Teams: a preset, your own
  save's party or PC boxes, or any Pokémon you pick; the host chooses the rules (Classic / Gen 4 / modern types), Shadow
  Pokémon on or off and the levels. If your router doesn't let the two PCs connect, the game says so.
- **Online trading with friends**, at the Pokémon Center PC in the story and from ONLINE on the title screen. Every
  Pokémon is checked; both say Yes before anything changes. Trade evolutions happen in the game's own scene.
- **Modern types** (New Game option: the Fairy type and the later type chart), **randomized starter**, **other languages**
  (German, French, Italian and Spanish from your own PAL disc; the port's own translations are machine-made,
  corrections welcome), **HD texture packs**, a **speedrun timer** with skip-the-logos and play statistics (caught /
  snagged / purified counts and steps are not done yet).
- Launcher: **save import** (Dolphin / GameCube, Game Boy Advance trade, Colosseum) and every page works with a controller.
- The port's screens look like the game's, with a loading screen; New Game and the save picker restart straight into the
  playthrough; the physical/special split is chosen per playthrough; the in-game SETTINGS page has a 60 fps row.
- Fixed: the Eevee-offer crash with Leaf / Ice Stone (Gen 4), the widescreen battle menu, black launcher pictures, menus
  too fast on high-refresh monitors; B backs out of the New Game setup.

Older versions (0.4.2 and before): the full history is on the [releases page](https://github.com/imyourhuckleberryponcho/Pokemon-XD-PC-Port/releases).
