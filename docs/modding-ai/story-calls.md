# Story calls: party, PC box, stashes, storage, mail and more

Exact signatures of Luau calls for story functions and field hooks (XD) that [story.md](story.md) does not list. Plain-words versions with
examples: [story-scripts.md](../modding/story-scripts.md) ("Party and PC box", "A mod's own storage", "P*DA mail", "Safari battles and money",
"Pokémon in the field"). Back to the [front page](README.md).

General rules for every call below: whole numbers only; a wrong argument is an ERROR that switches the mod's scripts off (message in the log), while
a refusal answers `false` (or a `status` text) and writes a log line. Calls that change the party, bag, PC or money are refused in a battle and need a
story function (a thread that may wait), not a hook. Check that a call exists before use on older ports: `if store_put then ... end`.

## Party and PC box

| Call | Answer | Notes |
|---|---|---|
| `party()` | list of members | Each member: `slot, species, level, moves, item, nature, ability, ivs{6}, evs{6}, shiny (0/1), shadow_row (0 = none), pp{} (same order as moves)`; a Shadow Pokémon's record also has `heart`, `purified` (0/1) |
| `box_pokemon(box, place)` | a member table or nil | PC box place, box 1 and up, place 1-30. nil when empty. Read only |
| `pc_pokemon(box, place)` | a member table or nil | Box 0 = the party (place 1-6), box 1 and up = the PC boxes. Read only |
| `show_pokemon_summary(slot)` / `show_pokemon_summary(box, place)` | boolean | The game's own summary; waits for input; false for a bad slot or an egg; refused in battle |
| `choose_party_slot()` | 1-6, or 0 on cancel | The game's party picker; waits for input; refused in battle |
| `set_party_item(slot, item)` | `{status = "ok"\|"refused"\|"no_such_item", old}` | What a party member holds (0 = nothing). The old item is answered, not given back: `give_item(r.old, 1)`. Not for eggs or mail |
| `set_party_move(slot, place 1-4, move)` | `{status = "ok"\|"refused", old}` | One move written without a screen, full PP; 0 removes it (the later ones move up). Not for eggs, closed Shadows, a move it knows, its only move |
| `party_box_swap(slot, box, place)` | boolean | A party member and a box Pokémon change places the way the game's PC does (healed; Shadow records say "in the box" / "in the party"). false for an empty slot or place; refused in battle |
| `box_put(slot, box, place)` | boolean | A party Pokémon goes into an EMPTY box place (as the game's deposit: healed); the party closes up |
| `box_clear(box, place)` | boolean | The box place is emptied for good; a Shadow row nobody holds any more goes back to "never met" |
| `release_party_pokemon(slot)` | boolean | The member leaves for good; later members move up. Only for a party that is the mod's own (a mode with its own save) |
| `heal_party_pokemon(slot, {hp = n \| "full", revive = "half" \| "full", status = true, all = true})` | `{status = "healed"\|"no_effect"\|"fainted"\|"hurt"\|"no_pokemon"\|"refused", hp, max_hp}` | `hp` below 0 takes HP away (never below 1: status `"hurt"`); an unknown field is an error; refused in battle |
| `give_party_pokemon{species, level, moves, ivs, shiny, shadow, shadow_moves, under, heart, ability, hidden_ability, extra_move, egg, pp_max, friendship}` | `{status = "party"\|"no_room"\|"already_have"\|"bad"\|"refused", slot[, hidden]}` | Party only, never the PC. `ivs` = one number or a list of 6. `shadow = <row>` gives that Shadow row's Pokémon as `species`; `shadow_moves` (up to 4) and `under` set the move places; `ability` 0 or 1; `hidden_ability = true` only where the Gen 5-7 hidden-ability rule is in force (the answer's `hidden` says whether it was given); `extra_move` = one more move; `egg = true` gives a party egg (no Shadow); `pp_max = {moves}` (at most 4) applies three PP Ups; `friendship` 0-255. Refused in battle |
| `hatch_party_egg(slot, species)` | boolean | Hatches the party egg in place; false for an empty slot, a different species or a Pokémon that is no egg. Outside battle |
| `evolve_party_pokemon(slot)` | `{status = "evolved"\|"stopped"\|"none"\|"refused", species}` | The game's own evolution scene, now, when the Pokémon should evolve by level. Only from a story function, never in battle |
| `purify_party_pokemon(slot)` | `{status = "purified"\|"not_shadow"\|"already"\|"refused", level_from, level, exp, learned, wanted, moves}` | What the Relic Stone does to one Shadow Pokémon, without its scene: full heal, record purified, stored experience given with the game's level steps. `wanted` = moves it could not learn (four known). The `exp_rules` level cap holds. No evolution, ribbon or nickname question |
| `reset_shadow_row(row)` | boolean | A Shadow row's record back to "never met"; refused while a party or box Pokémon holds the row |
| `shadow_species(row)` / `shadow_moves(row)` | species number / list of move numbers | Read only. `shadow_moves` is the disc's list for that row (empty when none) |
| `evolutions(species)` / `first_evolution(species)` | list / species number | What it evolves into (in this playthrough, also with randomized evolutions); the earliest species of its original line (itself when nothing evolves into it) |
| `learnset(species)` | `{level = {{move, level}...}, machines = {move...}, egg = {move...}}` | Read only. `machines` are machines 0-49 (HMs left out) |
| `species_moves(species)` | `{{move, how = "level"\|"machine"\|"tutor", level}...}` or nil | Every move the species can learn in this playthrough, as the Pokédex lists them. Read only |
| `item_count(item)` | number | How many of the item the bag holds, all slots together. Read only (`have_item` only says 1 or 0) |
| `set_money(n)` | boolean | The money becomes `n` (0 to 9999999). `on_money_changed` hears it |
| `money()` / `pay(n)` | number / boolean | `pay` takes `n` (1 to 9999999) only when the player has that much |

`on_pokemon_caught(function(species, level, slot, shadow, e))`: `slot` is 0 when the party was full and the Pokémon went to the PC box; then `e.box` and
`e.box_slot` say where, and `e` also has `ivs, shiny, shadow_row`. The handler runs inside the battle and cannot wait: remember the place and call
`party_box_swap` after the battle.

**`foe_phases(slot, member, phases)`** -> boolean (0.9.24, XD only; test with `if foe_phases then`). Call after `set_trainer_team(slot, ...)`, before `start_battle`. Gives that member
(1-6) extra lives in the one battle: lethal damage of any kind leaves it at 1 HP; after the action a scene plays and its HP refills. `phases` = list of 1-5 tables, one per extra
life, all fields optional: `hp` (1-32767, new max and current HP), `text` (string up to 120 bytes, `{name}` = its name), `item`, `moves` (1-4 move ids), `raise =
{attack, defense, speed, sp_attack, sp_defense}` (-6..6 stages), `cure` (default true: status removed), `shadow = true` (at most one phase; the member needs `shadow = <row>` in
`set_trainer_team`; it is a plain Pokemon until that phase, then the row's Shadow with its Shadow moves, snaggable; no `moves` in that phase). Unknown fields are an error.
Forgotten when the battle ends.
`set_trainer_team` members take `shadow = <row>`, `catch_rate = 1-255` (Shadow members only), `shiny = true` and `hp` (see [story.md](story.md)); the
rules for these are in story-scripts.md "Teams for one battle".

## Stashes: putting a party or a bag away

```lua
party_stash("name")                       -- whole party put away, party is then empty: number put away, or false + log line
party_restore("name")                     -- brought back after any Pokémon already in the party: the number back; the stash is gone
stashed_party("name")                     -- list of {species, level, shadow_row}; empty when nothing
bag_stash("name" [, {"balls","items","berries","tms","key_items","colognes"}])   -- pockets put away and emptied (default: balls, items, berries, tms, colognes): slots put away
bag_restore("name")                       -- those pockets emptied and filled from the stash again
bag_clear([{pockets}])                    -- pockets emptied for good, no copy kept: slots emptied
```

A name is 1 to 24 letters. Stashing under a name in use is refused (nothing is overwritten); restoring into a party without room is refused; all of
these are refused in battle. A party stash keeps each record whole and, for a Shadow Pokémon, its Shadow row's record; the row is not reset when
the party is put away, and `party_restore` leaves it as it is (with a log line) when another Pokémon holds that row by then. Stashes live in the
mod's storage collection `"~stash"`: read it with `store_*` if you must, never write it. Source: games/xd/src/script_store.cpp.

## The game's PC box as a chooser

`pc_pick{on_choose = "fn", header, note, count, of, marks = {{box, place, text, caption, mark = "normal"\|"shadow", summits}...}, straight, look = "small", details, tokens, append_marks, draft_party = {box*100+place...}}`
makes the PC box screen a chooser: A on a Pokémon calls the story function `fn(box, place)` (box 0 = party) and its whole-number answer is 1 (taken or
taken off: decide sound) or 0 (not allowed). `pc_pick(false)` ends it and puts a rental box's player boxes back. `straight = true`: the next PC the
player opens starts on the Pokémon screen. At most 60 marks per call; more with further calls that repeat `on_choose` and add `append_marks = true`.
`draft_party` (at most 6 entries) shows rental slots in the Z panel. `summits` (positive) draws a medal. `look = "small"` adds badges and the optional
`caption` (up to 32 bytes) under the icon; `tokens = balance` shows a coin amount. `pc_summary()` (inside `on_choose`, from a page choice) asks for the
native summary after the pages close; false elsewhere. Pages (`mod_page`, `mod_pick`) opened by `on_choose` show over the PC.

`rental_box(members [, "NAME"])` fills the PC's boxes with Pokémon made from lend_team-style members (30 a box, up to 240 members, name up to 9 letters,
at most 32 boxes); `rental_box(false)`, `pc_pick(false)` or `save_game()` bring the player's own boxes back byte for byte. `rental_update({member}, box, place)`
(one member, box 1-32, place 1-30) rebuilds one rental after an edit: boolean.

`name_entry{title, max (1-10), text}` opens the game's name-entry keyboard; answers the typed text (or `text` when DONE is chosen on an empty field), nil
when refused. Only from a story function. `mod_shop{currency = "money", ...}` sells for the player's own money (see story.md for the other fields).

## A mod's own storage

```lua
store_put("collection", key, {field = number | true | false | "text"})   -- true; false when the collection is full
store_get("collection", key)     -- the record (a table) or nil
store_remove("collection", key)  -- true when there was one
store_keys("collection")         -- keys as texts, sorted
store_count("collection")        -- number of records
```

`key` is a whole number or a short text. Limits (script_store.cpp): names (collection, key, field) 1-48 characters, at most 32 fields per record, texts
up to 200 characters, at most 32 collections per mod, at most 5000 records per collection. Truth values are kept as 1 / 0 and come back as numbers.
Stored in the save extension section `modstore` with the game's own save; a change after the last save is lost on a reset.

## P*DA mail

Declare in a data file: `{"add": {"mails": {"<name>": {"text": {"senderName": "...", "subject": "...", "contents": "..."}}}}}`.
`send_mail(name [, notice])` -> true when the mail went into the mailbox now; false when it is already there, the mailbox is full (32) or the mod adds
no such mail. `notice = false` skips the game's "you've got mail" screen. A mod sends only its own mails. `mail_received(name)` -> boolean. Mail numbers
start at 256 in the mods' order; a mail page does not wrap lines (write `{00}` for a new line).

## Battle starts and results

- `safari_battle{battle = <Poké Spot 1-3 \| name of this mod's battle row>, species, level, balls[, catch = 10-400, shiny = true\|false]}` -> boolean; queued, starts when the story function returns. The menu is BALL / ROCK / BAIT / RUN, the player's Pokémon is not shown and the bag is not used.
- `safari_result()` -> `{balls, caught (0\|1), ended = "caught"\|"fled"\|"ran"\|"no_balls"\|"", turns}` for the last safari battle; call it from `on_battle_end`.
- `shiny_odds()` -> N of "1 in N" (8192 is the game's).
- `edit_foe_member{member = 1-6, species, moves = {1 to 4 move numbers}[, was = <deck row>]}` -> boolean. Only inside `on_foe_team(function(battle, trainer, members, e))`; changes that member of the trainer being built for this one build (level, item, nature and the rest stay the deck row's; `was` makes the edit apply only when the slot holds that deck row).
- `on_foe_team(function(battle, trainer, members, e))` (hook `field.foe_team`): runs just before the game builds any foe team (story and field battles, the Colosseums' rounds, Battle CDs); `members` is a list of `{species, level, shadow}`; change a member with `edit_foe_member`. The hook answer is ignored. See [model-looks.md](../modding/model-looks.md).
- `model_looks{level = "story function", people = {{group, person, need}...}, trainers = {{trainer, need, first battle, last battle}...}}`: which marked model pieces (hair) show on which person or trainer; the story function answers the level, a piece is on while the level is at least `need`; draw only; at most 400 entries a call (more calls add up). See [model-looks.md](../modding/model-looks.md).
- `add_mode{id, label, room [, info, entrance, story]}`, `leave_mode()`, `mode()`, `mode_rules()` and the other mode calls: see [modes.md](modes.md).

## Field Pokémon and the picture

- `field_pokemon_clear()` gives every field model back (call it before a battle). `field_pokemon_hide(slot)`, `field_pokemon_release(slot)`, `field_pokemon_capacity()` and `field_pokemon_memory()` are in [story.md](story.md). `field_pokemon_limit()` (0.10.0; slots usable now, at most the capacity) and `field_pokemon_budget()` (0.10.0; 100 / 75 / 50 = share of decorative field Pokemon to keep drawing, 100 when the PC copes) are in [story.md](story.md).
- `field_walk(x, z, nx, nz, y, radius)` -> `{x, z, hit}`. All whole numbers in hundredths of a unit except `y` (units; the tested body sits 8.5 above it). Asks the map's collision (the one that holds the hero and the people) whether a ball of `radius` can go from (x, z) to (nx, nz): `x, z` is where it ends up (pushed clear of a wall) and `hit` is 1 when something was in the way. Start = end asks whether the spot is free. Read only (script_hooks.cpp `ApiFieldWalk`).
- `field_in_view(x, z [, y [, margin]])` -> boolean-like: true when the point is in the picture now (`margin` in degrees, may be negative; `y` left out = the hero's height).
- `camera_arena(on [, snap])` -> "ok". While on, the C stick turns the field camera around the hero (draw only); off eases it back, `snap = true` puts it back at once.
- `play_cry(species [, volume 1-100])` -> `"ok"` \| `"busy"` \| `"bad"`. Sound only.
- `place_name("name" [, "second line" [, "plate"\|"window"\|"band" [, seconds (default 3) [, delay in frames]]]])` shows a place's name over the game in the game's own window pieces.

## Minigame screens

Full list of `mg_*` calls with arguments: [minigames.md](../modding/minigames.md). `minigame_result()` -> the last `mg_end` result (a whole number; -1 when
the screen was closed by the player's L + R + START hold). `mg_pokemon(row, x, y, size [, shiny])` draws a Pokémon's small face with its middle at
(x, y): `row` 1-65535, `size` 1-480 (a face made from the disc's own pictures is drawn at most 96 wide); false when a number is out of range.
