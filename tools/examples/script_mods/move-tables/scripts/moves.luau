-- battle_tables{moves = {...}}: what a move does, changed for the NEXT battle only (docs/modding/story-scripts.md "Writing the game's tables: for ONE battle").
-- Each case below lends both sides a small team and changes the moves they know. The game's own moves are back when the battle ends.
local M = MOVE
local ROWS = {
  { move = M.SHADOW_BLITZ, priority = 1 },                                                        -- goes first
  { move = M.SHADOW_BREAK, effect_of = M.TAKE_DOWN },                                             -- the user is hurt by a quarter of the damage
  { move = M.SHADOW_END, effect_of = M.EXPLOSION, power = 150, accuracy = 100, targets = "others" },              -- hits everyone else, the user faints
  { move = M.SHADOW_WAVE, effect_of = M.FURY_ATTACK, power = 25, targets = "one" },               -- hits one target 2 to 5 times
  { move = M.SHADOW_BLAST, category = "special" },                                                -- Sp. Atk against Sp. Def
  { move = M.SHADOW_RAVE, hits_hidden = true },                                                   -- reaches Fly, Dig and Dive
  { move = M.SHADOW_MIST, effect_of = M.FAKE_TEARS },                                             -- both foes' Sp. Def goes down by 2
  { move = M.SHADOW_SHED, cures_user = true },                                                    -- also cures its user
}
local function mon(species, moves, level) return { species = species, level = level or 60, moves = moves, ivs = 31, nature = 0, ability = 0 } end
local S = SPECIES
-- case = { my two, the foe's two, changed or not }
local CASES = {
  hits  = { { mon(S.SNORLAX, { M.HARDEN }), mon(S.WAILORD, { M.HARDEN }) }, { mon(S.RATTATA, { M.SHADOW_BREAK }, 70), mon(S.GULPIN, { M.SHADOW_WAVE }) } },
  ends  = { { mon(S.SNORLAX, { M.HARDEN }), mon(S.WAILORD, { M.HARDEN }) }, { mon(S.RATTATA, { M.SHADOW_MIST }, 70), mon(S.AGGRON, { M.SHADOW_END }) } },
  mist  = { { mon(S.SNORLAX, { M.HARDEN }), mon(S.WAILORD, { M.HARDEN }) }, { mon(S.RATTATA, { M.SHADOW_MIST }, 70), mon(S.STARMIE, { M.SURF }) } },
  first = { { mon(S.JOLTEON, { M.HARDEN }), mon(S.WAILORD, { M.HARDEN }) }, { mon(S.SHUCKLE, { M.SHADOW_BLITZ }), mon(S.GULPIN, { M.SHADOW_BLAST }) } },
  fly   = { { mon(S.PIDGEOT, { M.FLY }), mon(S.DUGTRIO, { M.DIG }) }, { mon(S.SHUCKLE, { M.SHADOW_RAVE }), mon(S.GULPIN, { M.HARDEN }) } },
  shed  = { { mon(S.SNORLAX, { M.HARDEN }), mon(S.WAILORD, { M.HARDEN }) }, { mon(S.RATTATA, { M.SHADOW_SHED }, 70), mon(S.GULPIN, { M.HARDEN }) } },
}
local armed, turn = nil, 0
local function arm(name, changed)
  armed = name
  local c = CASES[name]
  log("case", name, changed and "changed" or "as the game has it", "teams", lend_team(c[1]), set_trainer_team(1, c[2]))
  if changed then log("tables armed:", battle_tables{ moves = ROWS }) end
end
for name in pairs(CASES) do
  story_function("moves_" .. name, function() arm(name, true) end)
  story_function("plain_" .. name, function() arm(name, false) end)
end
-- What the game refuses, and says so: an effect that only works as its own move.
story_function("moves_refused", function() battle_tables{ moves = { { move = M.SHADOW_BLITZ, effect_of = M.FLY } } } end)

on("battle.turn_start", function(e)
  turn = e.turn
  if armed == "shed" and turn == 1 then log("burn given:", set_status(1, 1, "burn", 9)) end
end)
on("battle.damage", function(e)
  if armed then log("turn", turn, "hit: move", e.move.id, "from", name_of("species", e.attacker.species), "on", name_of("species", e.defender.species), "damage", e.damage, "of", e.defender.hp) end
end)
on("battle.move_used", function(e)
  if armed then log("turn", turn, "used: move", e.move.id, "by", name_of("species", e.attacker.species), "left", e.attacker.hp, "of", e.attacker.max_hp) end
end)
on_battle_end(function(battle)
  if armed then log("battle", battle, "ended: Shadow End power", move_info(M.SHADOW_END).power, "Shadow Blast", move_info(M.SHADOW_BLAST).category) end
  armed = nil
end)
