# Battle form changes: a second form after Mega Evolution, a stone for an existing Mega

From port 0.9.19, a mod can let a Pokemon change form during a battle. The usual case is a second change after Mega Evolution, for example Mega Rayquaza to an "Ultimate Rayquaza" of your own.

Create `battle/special_actions.json` in your mod. The file holds an array. Use names from the game's tables, including the rows your mod adds. Every entry is a form change (a second kind, a stone for a Mega that exists already, is [below](#a-stone-of-your-own-for-a-mega-that-exists-already)):

```json
[
  {"kind":"form", "species":"Rayquaza (Test Mega)", "item":"Rayquazanite", "result":"Rayquaza (Ultimate)", "limit":"ultimate"}
]
```

| Field | Meaning |
|---|---|
| `kind` | `"form"`. |
| `species` | The starting form. For a second change after Mega Evolution use the Mega's own species row. |
| `item` | The item the Pokemon must hold. After a Mega Evolution use that Mega's stone. |
| `result` | The destination species row. Give it its own stats, ability and model. |
| `limit` | A name you choose. Entries with the same name can be used once in total per battle. Use a different name for an independent limit. |

## Example: Mega, then a second form

This builds on the custom Mega in [add-pokemon-moves-items.md](add-pokemon-moves-items.md#custom-mega-evolutions): `Rayquaza (Test Mega)` is the Mega, `Rayquazanite` its stone. Add a second species row in `data/*.json` and the file above:

```json
{
  "add": {
    "pokemon": {
      "Rayquaza (Ultimate)": {
        "copy": "Rayquaza (Test Mega)",
        "text": { "name": "ULTIMATE" }
      }
    }
  }
}
```

In battle, the Rayquaza holding Rayquazanite first Mega Evolves with the usual Mega Evolution row of the move menu. On a later turn the same menu shows a **Change Form** row named after the item. Press the same key as for Mega Evolution, choose a move, and the Pokemon changes form before the turn's attacks.

## How it behaves

- The choice appears only while the Pokemon is in the starting form and holds the item.
- The change runs before attacks, keeps the current HP and lasts through switches until the battle ends. The party record keeps the original species.
- A limit name works once per battle. It is independent of the Mega Evolution that each side gets.
- It works with custom Megas (`mega_stone`) and with ordinary battle forms. A Mega row and a form-change row for the same Pokemon and item are separate choices, taken one after the other.
- Online battles do not offer it (the battle protocol is unchanged, version 16). A replay of an offline battle remembers the choice; include the same mod when replaying.
- The ability of the destination species is used after the change.

## A stone of your own for a Mega that exists already

From port 0.9.21. The Gen 5-7 pack's Mega Rayquaza Mega Evolves because it knows Dragon Ascent. With `"kind":"mega"` an item of your mod starts that same Mega Evolution, without the move:

```json
[
  {"kind":"mega", "species":"Rayquaza", "item":"Rayquazanite", "result":"Rayquaza (Mega)"}
]
```

- `species` is the normal form, `result` a Mega form of that species: the pack's or one of your own rows with `mega_stone`. There is no `limit`: it is the side's one Mega Evolution, with the usual command in the menu.
- The held stone is looked at first, then the known move. Without the stone the move works as before.
- Both kinds go together: this entry, then a `"form"` entry from `Rayquaza (Mega)` with the same item gives Rayquaza, Mega Rayquaza and your own form in one battle.
- It needs the Gen 5-7 pack and the Mega Evolution rule. Not online and not in XG, like the form changes.
- For a Mega with stats and a model of its own, use `mega_stone` ([add-pokemon-moves-items.md](add-pokemon-moves-items.md#custom-mega-evolutions)); this kind only adds a trigger.

## Rules and checks

Duplicate choices (same species and item), a form cycle, an unknown name or a missing field reject the whole file. Look in the mod log for the file and line. Any other `kind` is rejected for now. Never bundle an extracted model or a converted player pack.

Test with a Pokemon holding the item, one holding another item, and a second attempt in the same battle. Check the party after the battle, and a switch out and back in. Run `xd_mod_check <mod folder> --disc <disc image> --strict`.
